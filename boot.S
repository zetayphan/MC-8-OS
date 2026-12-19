.code16
.global _start
_start:
 cli
 ljmp $0x1000,$(real-_start)
real:
 mov $0x1000,%ax
 mov %ax,%ds
 xor %ax,%ax
 mov %ax,%ss
 mov $0x7c00,%sp
 mov %ax,%es
 sti
 mov %dl,drive-_start
 # Read kernel explicitly, one 2048-byte CD sector at a time.
 movw $32,%cx
read_kernel:
 movw $1,dap+2-_start
 push %cx
 mov $dap-_start,%si
 mov drive-_start,%dl
 mov $0x4200,%ax
 int $0x13
 pop %cx
 jc disk_fail
 addw $0x80,dap+6-_start
 addl $1,dap+8-_start
 loop read_kernel
 # VBE mode 0x144 is not universal: use QEMU standard 0x118 or 0x140+; scan modes.
 xor %ax,%ax
 mov %ax,%es
 mov $0x500,%di
 mov $0x4f00,%ax
 movl $0x32454256,%es:(%di)
 int $0x10
 cmp $0x004f,%ax
 jne fail
 mov %es:0x50e,%si
 mov %es:0x510,%ax
 mov %ax,%fs
scan:
 mov %fs:(%si),%cx
 add $2,%si
 cmp $0xffff,%cx
 je fail
 push %si
 push %cx
 mov $0x700,%di
 mov $0x4f01,%ax
 int $0x10
 pop %cx
 pop %si
 cmp $0x004f,%ax
 jne scan
 cmpb $32,%es:0x719
 jne scan
 cmpw $800,%es:0x712
 jb scan
 cmpw $1024,%es:0x712
 ja scan
 cmpw $768,%es:0x714
 ja scan
 cmpw $600,%es:0x714
 jb scan
 testw $0x80,%es:0x700
 jz scan
 mov %cx,%bx
 or $0x4000,%bx
 mov $0x4f02,%ax
 int $0x10
 cmp $0x004f,%ax
 jne fail
 # E820 records at 0x900, count at 0x8f0
 xor %ebx,%ebx
 mov $0x900,%di
 movw $0,%es:0x8f0
emap:
 mov $0xe820,%eax
 mov $0x534d4150,%edx
 mov $24,%ecx
 movl $1,%es:20(%di)
 int $0x15
 jc done
 cmp $0x534d4150,%eax
 jne done
 incw %es:0x8f0
 add $24,%di
 cmp $0x1500,%di
 jae done
 test %ebx,%ebx
 jnz emap
done:
 cli
 in $0x92,%al
 or $2,%al
 out %al,$0x92
 lgdt gdtptr-_start
 mov %cr0,%eax
 or $1,%eax
 mov %eax,%cr0
 ljmpl $8,$protected
disk_fail:
 mov $0x0e44,%ax
 int $0x10
fail:
 mov $0x0e45,%ax
 int $0x10
 cli
1: hlt
 jmp 1b
.align 8
gdt: .quad 0,0x00cf9a000000ffff,0x00cf92000000ffff,0x00af9a000000ffff
gdtptr: .word 31
 .long gdt
drive: .byte 0
.align 4
dap: .byte 16,0
 .word 1,0,0x1080
 .quad 25
.code32
protected:
 mov $16,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %ax,%ss
 mov $0x90000,%esp
 cld
 mov $0x200000,%edi
 xor %eax,%eax
 mov $0x40000,%ecx
 rep stosl
 mov $0x10800,%esi
 mov $0x200000,%edi
 mov $16384,%ecx
 rep movsl
 mov $0x200000,%eax
 call *%eax
1: hlt
 jmp 1b
