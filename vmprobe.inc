/* Inspect actual page tables and exercise existing bounded Ring 3 tests. */
static unsigned probe_check(const char *name,int ok){print(ok?"PASS ":"FAIL ");print(name);print("\n");return !!ok;}
static void vmprobe(void){
 U64 pa=0;unsigned before=allocated_pages,ok=0;uint32_t cr0=read_cr0();
 print("NATIVE MAPPING / ISOLATION PROBE\nCR3 PHYSICAL BASE: ");print_num(read_cr3());print("\n");
 ok+=probe_check("PAGING AND WRITE PROTECT",(cr0&0x80010000u)==0x80010000u && read_cr3()==(uint32_t)pd);
 ok+=probe_check("KERNEL ENTRY IDENTITY MAP",translate((uint32_t)&kmain,&pa)&&pa==(uint32_t)&kmain);
 ok+=probe_check("NULL PAGE UNMAPPED",!translate(0,&pa));
 ok+=probe_check("KERNEL TEXT SUPERVISOR RO",(pte((uint32_t)__text_start)&7)==1 && !(pd[(uint32_t)__text_start>>22]&4));
 struct uproc a={{0}},b={{0}};static const uint8_t code[]={0xeb,0xfe};
 if(umake(&a,code,sizeof code)){
  if(umake(&b,code,sizeof code)){
   uint32_t *ad=a.p[0],*bd=b.p[0],*at=a.p[1],*bt=b.p[1];
   ok+=probe_check("PRIVATE PAGE DIRECTORIES",ad!=bd && (ad[UBASE>>22]&~4095u)==uphys(at) && (bd[UBASE>>22]&~4095u)==uphys(bt) && (ad[UBASE>>22]&7)==7 && (bd[UBASE>>22]&7)==7);
   int valid=1;for(unsigned i=0;i<3;i++){unsigned flags=i?7:5;valid &= (at[i]&7)==flags && (bt[i]&7)==flags && (at[i]&~4095u)==uphys(a.p[i+2]) && (bt[i]&~4095u)==uphys(b.p[i+2]) && a.p[i+2]!=b.p[i+2];}
   ok+=probe_check("PRIVATE CODE DATA STACK PERMISSIONS",valid);
   ok+=probe_check("USER RANGE ABSENT FROM KERNEL DIRECTORY",!(pd[UBASE>>22]&1));
   ok+=probe_check("SHARED KERNEL SUPERVISOR MAPPING",ad[(uint32_t)__text_start>>22]==pd[(uint32_t)__text_start>>22] && bd[(uint32_t)__text_start>>22]==pd[(uint32_t)__text_start>>22] && !(ad[(uint32_t)__text_start>>22]&4));
   ufree(&b);
  }else print("FAIL SECOND PROBE ALLOCATION\n");
  ufree(&a);
 }else print("FAIL FIRST PROBE ALLOCATION\n");
 print("STATIC CHECKS: ");print_num(ok);print("/8\n");
 user_test();extended_test();
 probe_check("PAGE BALANCE AND KERNEL CR3 RESTORED",before==allocated_pages && read_cr3()==(uint32_t)pd);
 print("VMPROBE END; REVIEW EACH RESULT\n");
}
