EXTERN g_nt_read_ssn:DWORD
EXTERN g_nt_write_ssn:DWORD
EXTERN g_nt_allocate_ssn:DWORD

.CODE

PUBLIC syscall_nt_read_virtual_mem
syscall_nt_read_virtual_mem PROC
	mov r10, rcx
	mov eax, DWORD PTR [g_nt_read_ssn]
	syscall
	ret
syscall_nt_read_virtual_mem ENDP

PUBLIC syscall_nt_write_virtual_mem
syscall_nt_write_virtual_mem PROC
	mov r10, rcx
	mov eax, DWORD PTR [g_nt_write_ssn]
	syscall
	ret
syscall_nt_write_virtual_mem ENDP

PUBLIC syscall_nt_allocate_virtual_mem
syscall_nt_allocate_virtual_mem PROC
	mov r10, rcx
	mov eax, DWORD PTR [g_nt_allocate_ssn]
	syscall
	ret
syscall_nt_allocate_virtual_mem ENDP

END
