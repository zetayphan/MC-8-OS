 .section .text.entry,"ax"
.global offline_entry
offline_entry: jmp offline_main
.text
.global irq0_entry,irq1_entry,exception_entry,mc_switch
irq0_entry: pushal; cld; call timer_irq; popal; iret
irq1_entry: pushal; cld; call keyboard_irq; popal; iret
.global irq12_entry
irq12_entry: pushal; cld; call mouse_irq; popal; iret
exception_entry: cli; call exception_handler
mc_switch:
 mov 4(%esp),%eax
 mov 8(%esp),%edx
 mov %esp,0(%eax)
 mov %ebx,4(%eax)
 mov %ebp,8(%eax)
 mov %esi,12(%eax)
 mov %edi,16(%eax)
 mov 0(%edx),%esp
 mov 4(%edx),%ebx
 mov 8(%edx),%ebp
 mov 12(%edx),%esi
 mov 16(%edx),%edi
 ret

.global page_fault_entry
page_fault_entry:
 cli
 cld
 mov 0(%esp),%eax
 mov 4(%esp),%edx
 push %edx
 push %eax
 call page_fault_handler
1: hlt
 jmp 1b

.global user_enter,user_exit_trap,user_fault_trap,user_timer_trap,user_syscall_trap
.global user_saved_sp,user_saved_flags
user_enter:
 pushfl
 pushal
 mov %esp,user_saved_sp
 cli
 mov 40(%esp),%eax
 mov %eax,%cr3
 mov $0x23,%ax
 mov %ax,%ds
 mov %ax,%es
 cmpl $0,resident_slice
 jne resident_restore
 push $0x23
 push user_entry_sp
 push $0x202
 push $0x1b
 push user_entry_ip
 xor %eax,%eax
 xor %ebx,%ebx
 xor %ecx,%ecx
 xor %edx,%edx
 xor %esi,%esi
 xor %edi,%edi
 xor %ebp,%ebp
 mov $0x23,%ax
 mov %ax,%fs
 mov %ax,%gs
 xor %eax,%eax
 iret
resident_restore:
 mov %ax,%fs
 mov %ax,%gs
 mov $resident_frame,%esi
 add $52,%esi
 mov $13,%ecx
1: sub $4,%esi
 push (%esi)
 loop 1b
 popal
 iret
user_syscall_trap:
 cli
 cld
 pushal
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 push %esp
 call user_syscall
 add $4,%esp
 test %eax,%eax
 jnz user_exit_trap
 mov $0x23,%ax
 mov %ax,%ds
 mov %ax,%es
 popal
 iret
user_fault_trap:
 cli
 cld
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 call user_fault
 jmp user_exit_trap
user_timer_trap:
 pushal
 cld
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 call timer_irq
 cmpl $0,user_active
 je 1f
 push %esp
 call schedule_tick
 add $4,%esp
 test %eax,%eax
 jnz user_exit_trap
1: mov $0x23,%ax
 mov %ax,%ds
 mov %ax,%es
 popal
 iret
user_exit_trap:
 cli
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %ax,%fs
 mov %ax,%gs
 mov $0x300000,%eax
 mov %eax,%cr3
 mov user_saved_sp,%esp
 popal
 popfl
 ret
.bss
.align 4
user_saved_sp: .long 0
.text
.global user_pf_trap
user_pf_trap:
 cli
 cld
 mov 0(%esp),%edx
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 push %edx
 call user_pf
 jmp user_exit_trap
