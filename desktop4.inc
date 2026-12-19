/* X.4: separate ELF report programs; scalar-only output broker. */
static unsigned desktop_ok,desktop_fail;
static uint8_t desktop_image[4096];
static unsigned dc;
static void db(unsigned v){desktop_image[84+dc++]=v;}
static void dw(unsigned v){for(unsigned i=0;i<4;i++)db(v>>(8*i));}
static void dcall(unsigned nr,unsigned arg){db(0xbb);dw(arg);db(0xb8);dw(nr);db(0xcd);db(0x80);}
/* Compact character loop uses immediate pointer to inline text in RX page. */
static void dtext(const char *s){unsigned n=0;while(s[n])n++;db(0xbe);dw(0); /* patched below */
 unsigned patch=dc-4;db(0xeb);db(n);unsigned start=dc;for(unsigned i=0;i<n;i++)db(s[i]);
 unsigned addr=UBASE+start;for(unsigned i=0;i<4;i++)desktop_image[84+patch+i]=addr>>(8*i);
 if(!n)return;db(0xb9);dw(n);db(0x0f);db(0xb6);db(0x1e);db(0xb8);dw(3);db(0xcd);db(0x80);db(0x46);db(0xe2);db(0xf3);
}
static void dnumber(const char *s,unsigned v){dtext(s);dcall(4,v);dcall(3,10);}
static void dfield(unsigned at,unsigned v){for(unsigned i=0;i<4;i++)desktop_image[at+i]=v>>(8*i);}
static int desktop_run(unsigned id){
 static const uint8_t hdr[]={127,69,76,70,1,1,1,0,0,0,0,0,0,0,0,0,2,0,3,0,1,0,0,0,0,0,0,64,52,0,0,0,0,0,0,0,0,0,0,0,52,0,32,0,1,0,0,0,0,0,0,0,1,0,0,0,84,0,0,0,0,0,0,64,0,0,0,64,0,0,0,0,0,0,0,0,5,0,0,0,1,0,0,0};
 for(unsigned i=0;i<84;i++)desktop_image[i]=hdr[i];dc=0;
 switch(id){
 case 0:dtext("[MONITOR]\n");dnumber("TICKS: ",timer_ticks);dnumber("KEYBOARD IRQ: ",keyboard_irqs);break;
 case 1:dtext("[FILES]\n");for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){dtext(ramfiles[i].name);dcall(3,10);}break;
 case 2:dtext("[MEMORY]\n");dnumber("ALLOCATED PAGES: ",allocated_pages);dnumber("USABLE KIB: ",usable_kib);break;
 case 3:dtext("[GRAPHICS]\n");dnumber("DRAW OPERATIONS: ",graphics_runs);if(fb){dnumber("WIDTH: ",fb->width);dnumber("HEIGHT: ",fb->height);}break;
 case 4:dtext("[JOBS]\n");dnumber("A: ",beta_jobs[0]);dnumber("B: ",beta_jobs[1]);dnumber("ROUNDS: ",beta_rounds);break;
 default:return 0;
 }
 dcall(2,21);dfield(68,dc);dfield(72,dc);
 struct uproc p={{0}};unsigned before=allocated_pages;if(!elf_load(desktop_image,84+dc,&p)){desktop_fail++;return 0;}
 desktop_session=1;desktop_output=0;unsigned r=urun(&p);desktop_session=0;ufree(&p);
 if(r==1&&desktop_output&&before==allocated_pages){desktop_ok++;return 1;}desktop_fail++;return 0;
}
static void app_launch(const char *name){for(unsigned i=0;i<5;i++)if(str_eq(name,desktop_apps[i])){app_launches++;print(desktop_run(i)?"APP EXIT OK\n":"APP FAILED\n");return;}print("UNKNOWN APP - TYPE APPS\n");}
static void desktop_test(void){unsigned ok=0;for(unsigned i=0;i<5;i++)ok+=desktop_run(i);print(ok==5?"PASS FIVE RING3 DESKTOP REPORTS\n":"FAIL DESKTOP REPORTS\n");}
static void desktop_stat(void){print("RING3 REPORTS OK: ");print_num(desktop_ok);print(" FAILED: ");print_num(desktop_fail);print("\n");}
