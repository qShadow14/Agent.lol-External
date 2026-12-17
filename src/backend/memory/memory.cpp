#include "./memory.hpp"

using namespace std;

int32_t get_pid_by_name(const wchar_t* process_name)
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
                int32_t pid = process_entry.th32ProcessID;
                CloseHandle(snapshot);
                return pid;
            }
        } while (Process32NextW(snapshot, &process_entry));
    }

    CloseHandle(snapshot);
    return 0;
}

HANDLE attach_by_pid(int32_t pid)
{
    HANDLE hProc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!hProc) return nullptr;
    return hProc;
}

bool detach(HANDLE& hProc)
{
    if (hProc) {
        CloseHandle(hProc);
        hProc = nullptr;
        return true;
    }
    return false;
}

std::uint64_t get_image_base_from_pid( std::int32_t pid )
{
    HANDLE snapshot = CreateToolhelp32Snapshot( TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid );

    if ( snapshot == INVALID_HANDLE_VALUE )
        return 0;

    MODULEENTRY32 module_entry{};
    module_entry.dwSize = sizeof( module_entry );

    if ( Module32First( snapshot, &module_entry ) )
    {
        std::uint64_t base_address = reinterpret_cast< std::uint64_t >( module_entry.modBaseAddr );

        CloseHandle( snapshot );
        return base_address;
    }

    CloseHandle( snapshot );
    return 0;
}

bool memory_t::read_buffer( std::uint64_t address, void* buf, size_t size, PSIZE_T bytes_read )
{
    return nt_read_virtual_mem( handle, ( PVOID )address, ( void* )buf, size, bytes_read );
}

bool memory_t::write_buffer( std::uint64_t address, void* buf, size_t size, PSIZE_T bytes_read )
{
    return nt_write_virtual_mem( handle, ( PVOID )address, ( void* )buf, size, bytes_read );
}
