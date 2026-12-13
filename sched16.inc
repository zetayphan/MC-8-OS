/* X.1: bounded batch scheduler with independent address spaces. */
#define X1_MAX 32
static struct uproc jobs16[X1_MAX];
static uint32_t frames16[X1_MAX][13];
static unsigned current16, switches16, scheduling16, last_result16, count16, last_count16, last_pass16;
static unsigned last_values16[X1_MAX];
unsigned resident_slice;uint32_t resident_frame[13];
unsigned schedule_tick(uint32_t *r){
 if(resident_slice){for(unsigned i=0;i<13;i++)resident_frame[i]=r[i];uresult=7;return 1;}
 if(!scheduling16)return user_tick();
 if(++uticks>=count16*4){uresult=6;return 1;}
 for(unsigned i=0;i<13;i++)frames16[current16][i]=r[i];
 current16=(current16+1)%count16; switches16++;active_proc=&jobs16[current16];
 uint32_t phys=uphys(jobs16[current16].p[0]);
 __asm__ volatile("mov %0,%%cr3"::"r"(phys):"memory");
 for(unsigned i=0;i<13;i++)r[i]=frames16[current16][i];
 return 0;
}
static void batch16(unsigned n){
 static const uint8_t code[]={0xff,0x05,0,0x10,0,0x40,0xeb,0xf8};
 unsigned before=allocated_pages, made=0;
 if(n<2||n>X1_MAX)return;
 last_count16=last_pass16=last_result16=switches16=0;
 for(unsigned j=0;j<n;j++){
  for(unsigned i=0;i<5;i++)jobs16[j].p[i]=0;
  if(!umake(&jobs16[j],code,sizeof code))break;
  made++;
  for(unsigned i=0;i<13;i++)frames16[j][i]=0;
  frames16[j][8]=UBASE;frames16[j][9]=0x1b;frames16[j][10]=0x202;frames16[j][11]=UBASE+0x3000;frames16[j][12]=0x23;
 }
 if(made==n){
  count16=n;current16=0;scheduling16=1;last_result16=urun(&jobs16[0]);scheduling16=0;
  last_count16=n;
  for(unsigned j=0;j<n;j++){last_values16[j]=*(uint32_t*)jobs16[j].p[3];if(last_values16[j])last_pass16++;}
 }else print("TASK ALLOCATION FAILED\n");
 for(unsigned j=0;j<made;j++)ufree(&jobs16[j]);
 print("PIT SWITCHES: ");print_num(switches16);print("\nTASKS RAN: ");print_num(last_pass16);print("/");print_num(n);print("\n");
 print(last_result16==6&&last_pass16==n&&switches16>=n-1?"PASS PREEMPTION\n":"FAIL PREEMPTION\n");
 print(allocated_pages==before?"PASS SCHEDULER PAGE BALANCE\n":"FAIL SCHEDULER PAGE BALANCE\n");
}
static void multitest16(void){batch16(2);}
static void sched16stat(void){print("CAPACITY: 32\nLAST SWITCHES: ");print_num(switches16);print(" TASKS RAN: ");print_num(last_pass16);print("/");print_num(last_count16);print(" RESULT: ");print_num(last_result16);print("\n");}
