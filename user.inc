/* V15: bounded synchronous Ring-3 jobs; no general executable loader. */
#define UBASE 0x40000000u
static uint64_t ugdt[6] __attribute__((aligned(8)));
static uint32_t utss[26] __attribute__((aligned(16)));
static uint8_t ustack[4096] __attribute__((aligned(16)));
volatile unsigned user_active;
static unsigned uresult,uticks,ucalls,urejected;
extern void user_enter(uint32_t),user_syscall_trap(void),user_fault_trap(void),user_timer_trap(void),user_pf_trap(void);
static void user_init(void){
 ugdt[0]=0;ugdt[1]=0x00cf9a000000ffffULL;ugdt[2]=0x00cf92000000ffffULL;
 ugdt[3]=0x00cffa000000ffffULL;ugdt[4]=0x00cff2000000ffffULL;
 uint32_t b=(uint32_t)utss;ugdt[5]=103ULL|((uint64_t)(b&0xffffff)<<16)|(0x89ULL<<40)|((uint64_t)(b>>24)<<56);
 utss[1]=(uint32_t)(ustack+sizeof ustack);utss[2]=0x10;utss[25]=104u<<16;
 struct idtr g={sizeof ugdt-1,(uint32_t)ugdt};
 __asm__ volatile("lgdt %0; mov $0x28,%%ax; ltr %%ax"::"m"(g):"eax","memory");
 set_gate(0x80,user_syscall_trap);idt[0x80].flags=0xee;
}
void user_fault(void){uresult=5;}
void user_pf(unsigned error){uint32_t addr;__asm__ volatile("mov %%cr2,%0":"=r"(addr));uresult=((error&7)==5 && addr==0x200000)?2:5;}
unsigned user_tick(void){if(++uticks>=50){uresult=3;return 1;}return 0;}
/* One user page table; allocate only mapped pages. Legacy slots retained for tests. */
struct uproc {void *p[5]; uint32_t entry,sp;};
static struct uproc *active_proc;
static uint32_t uphys(void *p){return (uint32_t)p-DIRECT_BASE;}
static void ufree(struct uproc *p){if(p->p[1]){uint32_t *t=p->p[1];for(unsigned i=0;i<1024;i++)if(t[i]&1)free_page((void*)(DIRECT_BASE+(t[i]&~4095u)));}if(p->p[1])free_page(p->p[1]);if(p->p[0])free_page(p->p[0]);for(unsigned i=0;i<5;i++)p->p[i]=0;}
static int uinit(struct uproc *p){for(unsigned i=0;i<5;i++)p->p[i]=0;p->p[0]=alloc_page();p->p[1]=alloc_page();if(!p->p[0]||!p->p[1]){ufree(p);return 0;}uint32_t *d=p->p[0];for(unsigned i=0;i<1024;i++)d[i]=pd[i];if(d[UBASE>>22]){ufree(p);return 0;}d[UBASE>>22]=uphys(p->p[1])|7;return 1;}
static int umap(struct uproc *p,unsigned i,unsigned flags){uint32_t *t=p->p[1];if(i>=1024||t[i])return 0;void *v=alloc_page();if(!v)return 0;t[i]=uphys(v)|flags;return 1;}
static uint8_t *uptr(struct uproc *p,uint32_t v,int wr){if(!p||v<UBASE||v-UBASE>=0x400000)return 0;uint32_t e=((uint32_t*)p->p[1])[(v-UBASE)>>12];if((e&5)!=5||(wr&&!(e&2)))return 0;return (uint8_t*)(DIRECT_BASE+(e&~4095u)+(v&4095));}
static int ucopy(struct uproc *p,uint32_t v,uint8_t *b,unsigned n,int to){if(n>4096||v<UBASE||v-UBASE>0x400000||n>0x400000-(v-UBASE))return 0;for(unsigned i=0;i<n;i++)if(!uptr(p,v+i,to))return 0;for(unsigned i=0;i<n;i++){uint8_t *q=uptr(p,v+i,to);if(to)*q=b[i];else b[i]=*q;}return 1;}
static int umake(struct uproc *p,const uint8_t *code,unsigned n){if(!code||!n||n>4096||!uinit(p))return 0;for(unsigned i=0;i<3;i++)if(!umap(p,i,i?7:5)){ufree(p);return 0;}for(unsigned i=0;i<3;i++)p->p[i+2]=uptr(p,UBASE+i*4096,0);for(unsigned i=0;i<n;i++)((uint8_t*)p->p[2])[i]=code[i];p->entry=UBASE;p->sp=UBASE+0x3000;return 1;}
uint32_t user_entry_ip,user_entry_sp;
static uint8_t syscall_buffer[4096];
/* pushal layout: edi esi ebp esp ebx edx ecx eax. Buffer calls use EBX address and ECX length. */
unsigned user_syscall(uint32_t *r){if(!user_active){return 1;}ucalls++;if(r[7]==5||r[7]==6){unsigned n=r[6];int to=r[7]==6;if(n>sizeof syscall_buffer){r[7]=~0u;return 0;}if(to)for(unsigned i=0;i<n;i++)syscall_buffer[i]=0;if(!ucopy(active_proc,r[4],syscall_buffer,n,to)){r[7]=~0u;return 0;}if(!to)for(unsigned i=0;i<n;i++)if(syscall_buffer[i]==10||(syscall_buffer[i]>=32&&syscall_buffer[i]<=126))putc(syscall_buffer[i]);r[7]=n;return 0;}if(desktop_session && r[7]==3){if(desktop_output<2048 && (r[4]==10 || (r[4]>=32 && r[4]<=126))){putc((char)r[4]);desktop_output++;r[7]=0;}else r[7]=~0u;return 0;}if(desktop_session && r[7]==4){if(desktop_output<2000){print_num(r[4]);desktop_output+=10;r[7]=0;}else r[7]=~0u;return 0;}if(r[7]==1){r[7]=0x15;return 0;}if(r[7]==2){uresult=r[4]==0x15?1:4;return 1;}urejected++;r[7]=~0u;return 0;}
static unsigned urun(struct uproc *p){
 uint32_t flags;__asm__ volatile("pushfl; pop %0; cli":"=r"(flags)::"memory");
 for(unsigned i=0;i<32;i++)set_gate(i,user_fault_trap);
 set_gate(14,user_pf_trap);set_gate(0x20,user_timer_trap);uresult=0;uticks=0;user_active=1;
 active_proc=p;user_entry_ip=p->entry;user_entry_sp=p->sp;user_enter(uphys(p->p[0]));user_active=0;active_proc=0;
 for(unsigned i=0;i<32;i++)set_gate(i,exception_entry);set_gate(14,page_fault_entry);set_gate(0x20,irq0_entry);
 __asm__ volatile("push %0; popfl"::"r"(flags):"memory","cc");return uresult;
}
static void user_test(void){
 /* Store private value, request scalar syscall, exit with returned value. */
 static const uint8_t good[]={0xc7,0x05,0x00,0x10,0x00,0x40,0x15,0,0,0,0xb8,1,0,0,0,0xcd,0x80,0x89,0xc3,0xb8,2,0,0,0,0xcd,0x80,0xeb,0xfe};
 static const uint8_t bad[]={0xa1,0x00,0x00,0x20,0x00,0xeb,0xfe};
 static const uint8_t loop[]={0xeb,0xfe};
 struct uproc a={{0}},b={{0}};unsigned ok=0;
 if(!umake(&a,good,sizeof good)){print("USER ALLOCATION FAILED\n");return;}
 if(!umake(&b,bad,sizeof bad)){ufree(&a);print("USER ALLOCATION FAILED\n");return;}
 if(urun(&a)==1){print("PASS RING3 SYSCALL EXIT\n");ok++;}
 if(*(uint32_t*)a.p[3]==0x15 && *(uint32_t*)b.p[3]==0 && a.p[3]!=b.p[3]){print("PASS PRIVATE DATA MAPPING\n");ok++;}
 if(urun(&b)==2){print("PASS SUPERVISOR ACCESS FAULT\n");ok++;}
 ((uint8_t*)b.p[2])[0]=loop[0];((uint8_t*)b.p[2])[1]=loop[1];
 if(urun(&b)==3){print("PASS TIMER TIMEOUT\n");ok++;}
 ufree(&a);ufree(&b);print(ok==4?"PASS USER SUBSYSTEM\n":"FAIL USER SUBSYSTEM\n");print("USER CHECKS PASSED: ");print_num(ok);print("/4\n");
}
