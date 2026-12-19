#include "./memory.hpp"

#include <cstring>
#include <string>

extern "C"
{
    unsigned long g_nt_read_ssn = 0;
    unsigned long g_nt_write_ssn = 0;
    unsigned long g_nt_allocate_ssn = 0;

    long syscall_nt_read_virtual_mem(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    long syscall_nt_write_virtual_mem(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    long syscall_nt_allocate_virtual_mem(HANDLE, PVOID*, ULONG_PTR, PSIZE_T, ULONG, ULONG);
}

namespace
{
    using read_fn = long(NTAPI*)(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    using write_fn = long(NTAPI*)(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    using allocate_fn = long(NTAPI*)(HANDLE, PVOID*, ULONG_PTR, PSIZE_T, ULONG, ULONG);

    read_fn g_read_fallback = nullptr;
    write_fn g_write_fallback = nullptr;
    allocate_fn g_allocate_fallback = nullptr;

    unsigned long ResolveSyscallNumber(const char* name)
    {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll)
            return 0;

        const auto fn = reinterpret_cast<const unsigned char*>(GetProcAddress(ntdll, name));
        if (!fn)
            return 0;

        for (int i = 0; i < 32; ++i)
        {
            if (fn[i] == 0xB8)
            {
                unsigned long number = 0;
                std::memcpy(&number, fn + i + 1, sizeof(number));
                return number;
            }
        }
        return 0;
    }

    void EnsureSyscalls()
    {
        static const bool initialized = [] {
            HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            if (ntdll)
            {
                g_read_fallback = reinterpret_cast<read_fn>(GetProcAddress(ntdll, "NtReadVirtualMemory"));
                g_write_fallback = reinterpret_cast<write_fn>(GetProcAddress(ntdll, "NtWriteVirtualMemory"));
                g_allocate_fallback = reinterpret_cast<allocate_fn>(GetProcAddress(ntdll, "NtAllocateVirtualMemory"));
            }

            g_nt_read_ssn = ResolveSyscallNumber("NtReadVirtualMemory");
            g_nt_write_ssn = ResolveSyscallNumber("NtWriteVirtualMemory");
            g_nt_allocate_ssn = ResolveSyscallNumber("NtAllocateVirtualMemory");
            return true;
        }();
        (void)initialized;
    }
}

extern "C" long nt_read_virtual_mem(HANDLE process, PVOID address, PVOID buffer, SIZE_T size, PSIZE_T bytes_read)
{
    EnsureSyscalls();
    if (g_nt_read_ssn)
        return syscall_nt_read_virtual_mem(process, address, buffer, size, bytes_read);
    return g_read_fallback ? g_read_fallback(process, address, buffer, size, bytes_read) : -1;
}

extern "C" long nt_write_virtual_mem(HANDLE process, PVOID address, PVOID buffer, SIZE_T size, PSIZE_T bytes_written)
{
    EnsureSyscalls();
    if (g_nt_write_ssn)
        return syscall_nt_write_virtual_mem(process, address, buffer, size, bytes_written);
    return g_write_fallback ? g_write_fallback(process, address, buffer, size, bytes_written) : -1;
}

extern "C" long nt_allocate_virtual_mem(HANDLE process, PVOID* address, ULONG_PTR zero_bits,
                                        PSIZE_T size, ULONG allocation_type, ULONG protect)
{
    EnsureSyscalls();
    if (g_nt_allocate_ssn)
        return syscall_nt_allocate_virtual_mem(process, address, zero_bits, size, allocation_type, protect);
    return g_allocate_fallback ? g_allocate_fallback(process, address, zero_bits, size, allocation_type, protect) : -1;
}

std::int32_t get_pid_by_name(const wchar_t* process_name)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;

    PROCESSENTRY32W process_entry{};
    process_entry.dwSize = sizeof(process_entry);

    if (Process32FirstW(snapshot, &process_entry))
    {
        do
        {
            if (_wcsicmp(process_entry.szExeFile, process_name) == 0)
            {
                const std::int32_t pid = static_cast<std::int32_t>(process_entry.th32ProcessID);
                CloseHandle(snapshot);
                return pid;
            }
        } while (Process32NextW(snapshot, &process_entry));
    }

    CloseHandle(snapshot);
    return 0;
}

HANDLE attach_by_pid(std::int32_t pid)
{
    return OpenProcess(PROCESS_VM_READ | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE,
                       static_cast<DWORD>(pid));
}

bool detach(HANDLE& hProc)
{
    if (hProc && hProc != INVALID_HANDLE_VALUE)
    {
        CloseHandle(hProc);
        hProc = nullptr;
        return true;
    }
    return false;
}

std::uint64_t get_image_base_from_pid(std::int32_t pid)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
                                               static_cast<DWORD>(pid));
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;

    MODULEENTRY32 module_entry{};
    module_entry.dwSize = sizeof(module_entry);

    if (Module32First(snapshot, &module_entry))
    {
        const auto base_address = reinterpret_cast<std::uint64_t>(module_entry.modBaseAddr);
        CloseHandle(snapshot);
        return base_address;
    }

    CloseHandle(snapshot);
    return 0;
}

memory_t::memory_t(std::int32_t process_id)
    : pid(process_id)
{
    EnsureSyscalls();
    handle = attach_by_pid(process_id);
    base = handle ? get_image_base_from_pid(process_id) : 0;
}

memory_t::memory_t(HANDLE process_handle, std::uint64_t image_base, std::int32_t process_id)
    : handle(process_handle), base(image_base), pid(process_id)
{
    EnsureSyscalls();
}

memory_t::~memory_t()
{
    if (handle && handle != INVALID_HANDLE_VALUE)
        CloseHandle(handle);
    handle = nullptr;
}

memory_t::memory_t(memory_t&& other) noexcept
    : handle(other.handle), base(other.base), pid(other.pid)
{
    other.handle = nullptr;
}

memory_t& memory_t::operator=(memory_t&& other) noexcept
{
    if (this != &other)
    {
        if (handle && handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);

        handle = other.handle;
        base = other.base;
        pid = other.pid;
        other.handle = nullptr;
    }
    return *this;
}

bool memory_t::read_buffer(std::uint64_t address, void* buf, size_t size, PSIZE_T bytes_read)
{
    if (!valid() || !buf)
        return false;

    SIZE_T read = 0;
    const long status = nt_read_virtual_mem(handle, reinterpret_cast<PVOID>(address), buf, size, &read);
    if (bytes_read)
        *bytes_read = read;
    return status >= 0 && read == size;
}

bool memory_t::write_buffer(std::uint64_t address, const void* buf, size_t size, PSIZE_T bytes_written)
{
    if (!valid() || !buf)
        return false;

    SIZE_T written = 0;
    const long status = nt_write_virtual_mem(handle, reinterpret_cast<PVOID>(address),
                                             const_cast<void*>(buf), size, &written);
    if (bytes_written)
        *bytes_written = written;
    return status >= 0 && written == size;
}
