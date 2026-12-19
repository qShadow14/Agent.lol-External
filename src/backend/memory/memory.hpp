#ifndef memory_hpp
#define memory_hpp

#include <windows.h>
#include <TlHelp32.h>

#include <cstddef>
#include <cstdint>

extern "C"
{
    long nt_read_virtual_mem(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    long nt_write_virtual_mem(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    long nt_allocate_virtual_mem(HANDLE, PVOID*, ULONG_PTR, PSIZE_T, ULONG, ULONG);
}

std::int32_t get_pid_by_name(const wchar_t* process_name);
std::uint64_t get_image_base_from_pid(std::int32_t pid);
HANDLE attach_by_pid(std::int32_t pid);
bool detach(HANDLE& hProc);

struct memory_t
{
    HANDLE handle = nullptr;
    std::uint64_t base = 0;
    std::int32_t pid = 0;

    memory_t() = default;
    explicit memory_t(std::int32_t process_id);
    memory_t(HANDLE process_handle, std::uint64_t image_base, std::int32_t process_id);
    ~memory_t();

    memory_t(const memory_t&) = delete;
    memory_t& operator=(const memory_t&) = delete;
    memory_t(memory_t&& other) noexcept;
    memory_t& operator=(memory_t&& other) noexcept;

    bool valid() const
    {
        return handle != nullptr && handle != INVALID_HANDLE_VALUE && base != 0;
    }

    template <typename T>
    T read(std::uint64_t address)
    {
        T value{};
        if (!valid())
            return value;

        SIZE_T bytes_read = 0;
        const long status = nt_read_virtual_mem(handle, reinterpret_cast<PVOID>(address),
                                                &value, sizeof(T), &bytes_read);
        if (status < 0 || bytes_read != sizeof(T))
            return T{};
        return value;
    }

    template <typename T>
    bool write(std::uint64_t address, const T& value)
    {
        if (!valid())
            return false;

        SIZE_T bytes_written = 0;
        const long status = nt_write_virtual_mem(handle, reinterpret_cast<PVOID>(address),
                                                 const_cast<T*>(&value), sizeof(T), &bytes_written);
        return status >= 0 && bytes_written == sizeof(T);
    }

    bool read_buffer(std::uint64_t address, void* buf, size_t size, PSIZE_T bytes_read = nullptr);
    bool write_buffer(std::uint64_t address, const void* buf, size_t size, PSIZE_T bytes_written = nullptr);
};

#endif
