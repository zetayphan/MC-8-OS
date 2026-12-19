static volatile int mx=100,my=100;static volatile unsigned mb,mpackets;static unsigned mpos;static uint8_t mbytes[3];static int mouse_ready; static int mouse_w=800,mouse_h=600;
static volatile unsigned click_head,click_tail,click_dropped,click_received;
static volatile struct {int x,y;} click_queue[32];
static void mouse_byte(uint8_t b){if(!mpos&&!(b&8))return;mbytes[mpos++]=b;if(mpos!=3)return;mpos=0;if(!(mbytes[0]&192)){mx+=(int)mbytes[1]-((mbytes[0]&16)?256:0);my-=(int)mbytes[2]-((mbytes[0]&32)?256:0);if(mx<0)mx=0;if(my<0)my=0;if(mx>=mouse_w)mx=mouse_w-1;if(my>=mouse_h)my=mouse_h-1;} b=mbytes[0]&7;if((b&1)&&!(mb&1)){unsigned next=(click_head+1)&31;click_received++;if(next!=click_tail){click_queue[click_head].x=mx;click_queue[click_head].y=my;click_head=next;}else click_dropped++;}mb=b;mpackets++;}
static int pswait(void){for(unsigned i=0;i<100000;i++)if(!(inb(0x64)&2))return 1;return 0;}
static int msend(unsigned b){if(!pswait())return 0;outb(0x64,0xd4);if(!pswait())return 0;outb(0x60,b);for(unsigned i=0;i<100000;i++){unsigned s=inb(0x64);if(s&1){unsigned v=inb(0x60);if(s&32)return v==0xfa;else enqueue_scancode(v);}}return 0;}
static void mouse_init(void){
 if(!pswait())return;outb(0x64,0xa8);
 if(!pswait())return;outb(0x64,0x20);
 unsigned i;for(i=0;i<100000 && !(inb(0x64)&1);i++);if(i==100000)return;
 unsigned cfg=inb(0x60);if(!pswait())return;outb(0x64,0x60);if(!pswait())return;outb(0x60,(cfg|2)&~32);
 mouse_ready=msend(0xf6)&&msend(0xf4);
}
static volatile unsigned mouse_irqs;
void mouse_irq(void){mouse_irqs++;unsigned st=inb(0x64);if((st&33)==33)mouse_byte(inb(0x60));outb(0xa0,0x20);outb(0x20,0x20);}

