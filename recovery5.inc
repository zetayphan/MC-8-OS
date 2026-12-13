/* X.5: explicit snapshot recovery; never write while inspecting. */
static unsigned recovery_mode;
static void recovery_status(void){
 print("RECOVERY: SAVE DISABLED; RECOVERLOAD REPLACES UNSAVED FILES\n");
 if(!ata_sector(0,0,diskbuf)||!diskmagic()){print("NO MC8 DISK\n");return;}
 for(unsigned i=0;i<2;i++){print("SNAPSHOT ");print_num(i);if(diskread(i)){print(" VALID GENERATION ");print_num(((unsigned*)diskbuf)[1]);print("\n");}else print(" INVALID OR EMPTY\n");}
}
static void recover_load(void){
 if(!ata_sector(0,0,diskbuf)||!diskmagic()){print("NO MC8 DISK\n");return;}
 unsigned best=0,slot=0;for(unsigned i=0;i<2;i++)if(diskread(i)&&((unsigned*)diskbuf)[1]>best){best=((unsigned*)diskbuf)[1];slot=i;}
 if(!best||!diskread(slot)||((unsigned*)diskbuf)[1]!=best){print("NO VALID SNAPSHOT; RAM UNCHANGED\n");return;}
 for(unsigned i=0;i<sizeof ramfiles;i++)((uint8_t*)ramfiles)[i]=diskbuf[16+i];diskgen=best;diskslot=slot;diskready=1;print("RECOVERED GENERATION ");print_num(best);print("\n");
}
static void hardening_test(void){
 unsigned before=allocated_pages,ok=0;void *p=alloc_page();
 if(p){int a=!free_page((uint8_t*)p+1);int b=free_page(p);int c=!free_page(p);if(a&&b&&c&&allocated_pages==before){ok++;print("PASS INVALID FREE AND PAGE BALANCE\n");}}
 if(!kmalloc((size_t)-1)&&!kmalloc(0)){ok++;print("PASS HEAP SIZE VALIDATION\n");}
 print(ok==2?"PASS MEMORY HARDENING\n":"FAIL MEMORY HARDENING\n");print("HARDENING CHECKS PASSED: ");print_num(ok);print("/2\n");
}
