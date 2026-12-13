#include <stdint.h>
#include <stddef.h>
#define U64 uint64_t
#define MAGIC0 0xc7b1dd30df4c8b88ULL
#define MAGIC1 0x0a82e883a194f07bULL
struct framebuffer {void *address;U64 width,height,pitch;uint16_t bpp;uint8_t memory_model,red_mask_size,red_mask_shift,green_mask_size,green_mask_shift,blue_mask_size,blue_mask_shift;uint8_t unused[7];U64 edid_size;void *edid;U64 mode_count;void *modes;};
struct fb_response {U64 revision,count;struct framebuffer **items;};
struct fb_request {U64 id[4],revision;volatile struct fb_response *response;};
struct hhdm_response {U64 revision,offset;};
struct hhdm_request {U64 id[4],revision;volatile struct hhdm_response *response;};
struct mmap_entry {U64 base,length,type;};
struct mmap_response {U64 revision,count;struct mmap_entry **entries;};
struct mmap_request {U64 id[4],revision;volatile struct mmap_response *response;};
__attribute__((used,section(".limine_requests_start"))) static volatile U64 start[2]={0xf6b8f4b39de7d1aeULL,0xfab91a6940fcb9cfULL};
__attribute__((used,section(".limine_requests"))) static volatile U64 base_rev[3]={0xf9562b2d5c95a6c8ULL,0x6a7b384944536bdcULL,3};
__attribute__((used,section(".limine_requests"))) static volatile struct fb_request fb_req={{MAGIC0,MAGIC1,0x9d5827dcd881dd75ULL,0xa3148604f6fab11bULL},0,0};
__attribute__((used,section(".limine_requests"))) static volatile struct mmap_request map_req={{MAGIC0,MAGIC1,0x67cf3d9d378a806fULL,0xe304acdfc50c3c62ULL},0,0};
__attribute__((used,section(".limine_requests"))) static volatile struct hhdm_request hhdm_req={{MAGIC0,MAGIC1,0x48dcf1cb8ad2b852ULL,0x63984e959a98244bULL},0,0};
__attribute__((used,section(".limine_requests_end"))) static volatile U64 end[2]={0xadc0e0531bb10d03ULL,0x9572709f31764c62ULL};
static struct framebuffer *fb;
static unsigned col=0,row=0;
static inline uint8_t inb(uint16_t p);static inline void outb(uint16_t p,uint8_t v);
static U64 usable_kib=0,region_count=0;
static U64 next_page=0,end_page=0,hhdm_offset=0,allocated_pages=0;
static void *free_pages[4096]; static unsigned free_count=0;
static U64 chosen_region_bytes=0;
static volatile U64 keyboard_irqs=0, dropped_keys=0;static volatile U64 timer_ticks=0;static volatile U64 task_steps[2]={0,0};static volatile unsigned active_task __attribute__((unused))=0; static volatile U64 last_exception=~0ULL;
static void *alloc_page(void){if(free_count){void *v=free_pages[--free_count];allocated_pages++;uint8_t *b=v;for(unsigned i=0;i<4096;i++)b[i]=0;return v;}if(next_page==0||next_page+4096>end_page)return 0;U64 p=next_page;next_page+=4096;allocated_pages++;uint8_t *v=(uint8_t*)(uintptr_t)(p+hhdm_offset);for(unsigned i=0;i<4096;i++)v[i]=0;return v;}
/* V14: 4 KiB supervisor mappings, page tables in reserved 3-4 MiB. */
#define DIRECT_BASE 0xC0000000u
#define DIRECT_LIMIT 0x20000000u
static uint32_t *const pd=(uint32_t*)0x300000;
static unsigned table_count;
static int paging_active;
extern char __text_start[], __ro_end[];
static uint32_t read_cr0(void){uint32_t x;__asm__ volatile("mov %%cr0,%0":"=r"(x));return x;}
static U64 read_cr3(void){uint32_t x;__asm__ volatile("mov %%cr3,%0":"=r"(x));return x;}
static int map4(uint32_t va,uint32_t pa,unsigned flags){
 unsigned d=va>>22;uint32_t *t;
 if(!(pd[d]&1)){
  if(table_count>=255)return 0;
  t=(uint32_t*)(0x301000+4096*table_count++);
  for(unsigned i=0;i<1024;i++)t[i]=0;
  pd[d]=(uint32_t)t|3;
 }else t=(uint32_t*)(pd[d]&~4095u);
 t[(va>>12)&1023]=(pa&~4095u)|flags|1;return 1;
}
static uint32_t pte(uint32_t va){uint32_t d=pd[va>>22];if(!(d&1))return 0;return ((uint32_t*)(d&~4095u))[(va>>12)&1023];}
static int translate(U64 va,U64 *pa){if(va>0xffffffffULL)return 0;if(!paging_active){*pa=va;return 1;}uint32_t e=pte((uint32_t)va);if(!(e&1))return 0;*pa=(e&~4095u)|(va&4095);return 1;}
static int paging_init(void){
 if(!next_page || end_page<=next_page)return 0;
 for(unsigned i=0;i<1024;i++)pd[i]=0;
 for(uint32_t p=4096;p<0x400000;p+=4096){unsigned f=(p>=(uint32_t)__text_start&&p<(uint32_t)__ro_end)?0:2;if(!map4(p,p,f))return 0;}
 for(U64 p=next_page;p<end_page;p+=4096)if(!map4(DIRECT_BASE+(uint32_t)p,(uint32_t)p,2))return 0;
 U64 start=(uint32_t)fb->address,end=start+fb->pitch*fb->height;
 if(start<0x400000 || end>0x100000000ULL||end<=start|| (start<0xE0000000ULL && end>DIRECT_BASE))return 0;
 for(U64 p=start&~4095ULL;p<end;p+=4096)if(!map4((uint32_t)p,(uint32_t)p,2|16))return 0;
 __asm__ volatile("mov %0,%%cr3"::"r"((uint32_t)pd):"memory");
 uint32_t cr0=read_cr0()|0x80010000u;
 __asm__ volatile("mov %0,%%cr0"::"r"(cr0):"memory");
 paging_active=1;hhdm_offset=DIRECT_BASE;return 1;
}
static void *last_alloc=0;
static int free_page(void *v){if(!allocated_pages||!v||((uintptr_t)v&4095)||free_count>=4096|| (U64)(uintptr_t)v<hhdm_offset+end_page-chosen_region_bytes || (U64)(uintptr_t)v>=hhdm_offset+next_page)return 0;for(unsigned i=0;i<free_count;i++)if(free_pages[i]==v)return 0;free_pages[free_count++]=v;if(allocated_pages)allocated_pages--;return 1;}
static uint8_t *heap_cur=0;static size_t heap_left=0;
static void *kmalloc(size_t n){if(!n||n>4096)return 0;n=(n+15u)&~(size_t)15u;if(!n||n>4096)return 0;if(n>heap_left){heap_cur=alloc_page();heap_left=heap_cur?4096:0;}if(n>heap_left)return 0;void *p=heap_cur;heap_cur+=n;heap_left-=n;return p;}
struct idt_entry{uint16_t low,selector;uint8_t zero,flags;uint16_t high;}__attribute__((packed));
struct idtr{uint16_t limit;uint32_t base;}__attribute__((packed));
static struct idt_entry idt[256];
extern void irq12_entry(void),irq1_entry(void),irq0_entry(void),exception_entry(void),page_fault_entry(void);
static void set_gate(unsigned n,void (*handler)(void)){uint32_t a=(uintptr_t)handler;idt[n]=(struct idt_entry){a,8,0,0x8e,a>>16};}
static volatile unsigned key_head=0,key_tail=0;static volatile uint8_t key_queue[128];
static volatile U64 heartbeat=0, poll_checks=0; static volatile U64 polled_keys=0, received_scancodes=0; static volatile uint8_t last_scancode=0;
static volatile U64 consumed_scancodes=0, decoded_chars=0; static volatile uint8_t last_consumed=0;
static void enqueue_scancode(uint8_t sc){received_scancodes++;last_scancode=sc;unsigned next=(key_head+1)&127u;if(next!=key_tail){key_queue[key_head]=sc;key_head=next;}else dropped_keys++;}
#include "mouse.inc"
static void poll_keyboard(void){poll_checks++;/* PS/2 status bit 0 indicates pending output. Avoid reading port 0x60 otherwise. */
 for(unsigned n=0;n<16 && (inb(0x64)&1u);n++){unsigned st=inb(0x64);if(st&32)break;uint8_t sc=inb(0x60);enqueue_scancode(sc);polled_keys++;}
}
void timer_irq(void){timer_ticks++;outb(0x20,0x20);}
static void serial_text(const char *s);
void exception_handler(void){last_exception=1;serial_text("\nFATAL CPU EXCEPTION\n");__asm__ volatile("cli");for(;;)__asm__ volatile("hlt");}
static void serial_hex32(uint32_t x){char b[9];for(unsigned i=0;i<8;i++)b[i]="0123456789ABCDEF"[(x>>(28-4*i))&15];b[8]=0;serial_text(b);}
void page_fault_handler(uint32_t error,uint32_t ip){uint32_t addr;__asm__ volatile("mov %%cr2,%0":"=r"(addr));last_exception=14;serial_text("\nPAGE FAULT CR2=");serial_hex32(addr);serial_text(" ERROR=");serial_hex32(error);serial_text(" EIP=");serial_hex32(ip);serial_text("\nHALTED\n");for(;;)__asm__ volatile("cli; hlt");}
void keyboard_irq(void){keyboard_irqs++;unsigned st=inb(0x64);if((st&33)==1)enqueue_scancode(inb(0x60));outb(0x20,0x20);}
static void timer_keyboard_init(void){
  __asm__ volatile("cli" ::: "memory");
  /* Remap PIC to vectors 0x20..0x2f; mask all IRQs except PIT IRQ0.
     Keyboard IRQ1 is enabled with polling retained as a fallback. */
  outb(0x21,0xff);outb(0xa1,0xff);
  outb(0x20,0x11);outb(0xa0,0x11);
  outb(0x21,0x20);outb(0xa1,0x28);
  outb(0x21,0x04);outb(0xa1,0x02);
  outb(0x21,0x01);outb(0xa1,0x01);
  for(unsigned i=0;i<32;i++)set_gate(i,exception_entry);
  set_gate(14,page_fault_entry);
  set_gate(0x20,irq0_entry);
  set_gate(0x21,irq1_entry);set_gate(0x2c,irq12_entry);
  struct idtr d={(uint16_t)(sizeof(idt)-1),(U64)(uintptr_t)idt};
  __asm__ volatile("lidt %0"::"m"(d):"memory");
  /* PIT divisor 11932: approximately 100 Hz. */
  outb(0x43,0x36);outb(0x40,0x9c);outb(0x40,0x2e);
  /* Unmask IRQ0 and IRQ1 only. */
  outb(0x21,mouse_ready?0xf8:0xfc);outb(0xa1,mouse_ready?0xef:0xff);
  __asm__ volatile("sti" ::: "memory");
}

static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
/* COM1, 115200 baud, 8N1. Bounded TX waits prevent absent UART hangs. */
static unsigned serial_ready, serial_tx, serial_rx, serial_dropped, serial_errors;
static void serial_init(void){
 outb(0x3f9,0);outb(0x3fb,0x80);outb(0x3f8,1);outb(0x3f9,0);
 outb(0x3fb,3);outb(0x3fa,0xc7);outb(0x3fc,3);
 serial_ready=inb(0x3fd)!=0xff;
}
static void serial_raw(char c){
 if(!serial_ready)return;
 for(unsigned i=0;i<10000;i++)if(inb(0x3fd)&0x20){outb(0x3f8,(uint8_t)c);serial_tx++;return;}
 serial_dropped++;
}
static void serial_char(char c){if(c=='\n')serial_raw('\r');serial_raw(c);}
static void serial_text(const char *s){while(*s)serial_char(*s++);}

/* 5x7 bitmap font: uppercase, digits, and shell punctuation. */
static const uint8_t font[44][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
{14,17,17,15,1,1,14},{0,0,0,31,0,0,0},{0,4,4,31,4,4,0},
{0,0,0,0,0,12,12},{0,4,4,0,4,4,0},{1,2,4,8,16,0,0},
{0,0,31,0,31,0,0},{0,0,0,0,0,0,0},{31,16,16,16,16,16,31}};
static unsigned glyph_index(char c){if(c>='a'&&c<='z')c-=32;if(c>='A'&&c<='Z')return (unsigned)(c-'A');if(c>='0'&&c<='9')return (unsigned)(c-'0'+26);switch(c){case '-':return 36;case '+':return 37;case '.':return 38;case ':':return 39;case '/':return 40;case '=':return 41;case ' ':return 42;default:return 43;}}
static uint32_t packed_color(uint32_t rgb){static uint32_t last=~0u,value;if(last!=rgb){last=rgb;value=(((rgb>>16)&255)>>(8-fb->red_mask_size))<<fb->red_mask_shift | (((rgb>>8)&255)>>(8-fb->green_mask_size))<<fb->green_mask_shift | ((rgb&255)>>(8-fb->blue_mask_size))<<fb->blue_mask_shift;}return value;}
static void pixel(unsigned x,unsigned y,uint32_t rgb){if(!fb||x>=fb->width||y>=fb->height||fb->bpp!=32)return;volatile uint32_t *p=(volatile uint32_t*)((uint8_t*)fb->address+y*fb->pitch+x*4);*p=packed_color(rgb);}
/* V8.2 native framebuffer theme: no browser overlay or simulated diagnostics. */
#define BG 0x000000
#define WHITE 0xeeeeee
#define BLUE 0x299aff
#define GREEN 0x52ee67
static uint32_t ink=WHITE;
static unsigned text_left=4, text_top=7, text_scale=2;
static void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t color){uint32_t c=packed_color(color);for(unsigned yy=y;yy<y+h&&yy<fb->height;yy++){volatile uint32_t *p=(volatile uint32_t*)((uint8_t*)fb->address+yy*fb->pitch);for(unsigned xx=x;xx<x+w&&xx<fb->width;xx++)p[xx]=c;}}
static unsigned bar_dirty=1;
static void clear(void){bar_dirty=1;rect(0,0,(unsigned)fb->width,(unsigned)fb->height,BG);col=row=0;}
static void draw_glyph(unsigned px,unsigned py,char c,unsigned scale,uint32_t color){unsigned idx=glyph_index(c);for(unsigned y=0;y<7;y++)for(unsigned x=0;x<5;x++)if(font[idx][y]&(1u<<(4-x)))rect(px+x*scale,py+y*scale,scale,scale,color);}
static unsigned cell_w(void){return 6*text_scale+2;}
static unsigned cell_h(void){return 9*text_scale+3;}
/* V10.1: bounded native scrollback; no host/browser scrolling required. */
#define HISTORY_LINES 256u
#define HISTORY_COLS 128u
static char history[HISTORY_LINES][HISTORY_COLS];
static uint16_t history_len[HISTORY_LINES];
static unsigned hist_line=0, hist_col=0, scroll_offset=0;
static uint8_t extended_key=0;
static unsigned view_rows(void){
 unsigned usable=(unsigned)fb->height > text_top ? (unsigned)fb->height-text_top : cell_h();
 /* Keep the bottom-right diagnostic overlay from obscuring the input region. */
 if(usable>180)usable-=120;
 unsigned n=usable/cell_h();return n?n:1;
}
static unsigned view_cols(void){
 unsigned usable=(unsigned)fb->width>text_left?(unsigned)fb->width-text_left:cell_w();
 unsigned n=usable/cell_w();if(n>HISTORY_COLS-1)n=HISTORY_COLS-1;return n?n:1;
}
static void render_history(void){
 unsigned bottom=text_top+view_rows()*cell_h();if(bottom>fb->height)bottom=fb->height;
 if(bottom>text_top)rect(0,text_top,(unsigned)fb->width,bottom-text_top,BG);
 unsigned rows=view_rows(), cols=view_cols();
 unsigned first=(hist_line+1>rows+scroll_offset)?hist_line+1-rows-scroll_offset:0;
 for(unsigned r=0;r<rows;r++){
  unsigned seq=first+r;if(seq>hist_line)break;
  unsigned idx=seq%HISTORY_LINES,len=history_len[idx];if(len>cols)len=cols;
  for(unsigned c=0;c<len;c++)draw_glyph(text_left+c*cell_w(),text_top+r*cell_h(),history[idx][c],text_scale,WHITE);
 }
 /* A blue viewport marker distinguishes scrollback from live output. */
 if(scroll_offset)rect((unsigned)fb->width-5,text_top,4,12,BLUE);
 col=hist_col;row=hist_line-first;
}
static void next_history_line(void){
 hist_line++;hist_col=0;unsigned idx=hist_line%HISTORY_LINES;
 history_len[idx]=0;
 if(scroll_offset)scroll_offset=0;
}
static void putc(char c){
 serial_char(c);
 if(c=='\n'){next_history_line();render_history();return;}
 unsigned cols=view_cols();if(hist_col>=cols)next_history_line();
 unsigned idx=hist_line%HISTORY_LINES;
 history[idx][hist_col++]=c;
 if(history_len[idx]<hist_col)history_len[idx]=(uint16_t)hist_col;
 if(!scroll_offset){
  unsigned rows=view_rows(),first=hist_line+1>rows?hist_line+1-rows:0;
  if(hist_line-first>=rows){render_history();return;}
  draw_glyph(text_left+(hist_col-1)*cell_w(),text_top+(hist_line-first)*cell_h(),c,text_scale,ink);
 }
}
static void scroll_page(int direction){
 unsigned step=view_rows()>2?view_rows()-2:1;
 if(direction>0){unsigned available=hist_line<HISTORY_LINES?hist_line:HISTORY_LINES-1;
  unsigned max=available>view_rows()?available-view_rows()+1:0;
  scroll_offset=(scroll_offset+step>max)?max:scroll_offset+step;
 }else scroll_offset=scroll_offset>step?scroll_offset-step:0;
 render_history();
}
static void history_backspace(void){
 if(!hist_col)return;hist_col--;unsigned idx=hist_line%HISTORY_LINES;
 history_len[idx]=(uint16_t)hist_col;render_history();
}
static void print(const char *s){while(*s)putc(*s++);}
static void color_print(const char *s,uint32_t c){uint32_t old=ink;ink=c;print(s);ink=old;}
/* Native V10 home screen, drawn by the guest kernel (not the browser portal). */
static void label_at(unsigned x,unsigned y,const char *s,unsigned scale,uint32_t color){
 for(unsigned i=0;s[i] && x+(i+1)*6*scale<fb->width;i++)draw_glyph(x+i*6*scale,y,s[i],scale,color);
}
static void boot_banner(void){bar_dirty=1;
 clear();
 unsigned w=(unsigned)fb->width;
 unsigned compact=w<1100;
 unsigned sc=compact?1:2;
 unsigned margin=compact?10:20;
 unsigned top_h=compact?86:126;
 rect(margin,8,w-2*margin,3,BLUE);
 rect(margin,top_h,w-2*margin,3,BLUE);
 rect(margin,8,3,top_h-5,BLUE);
 rect(w-margin-3,8,3,top_h-5,BLUE);
 label_at(margin+22,compact?24:28,"MC-8",compact?5:8,BLUE);
 label_at(compact?260:390,compact?24:32,"MC-8 NATIVE OS X FINAL",compact?2:4,WHITE);
 label_at(compact?260:390,compact?53:88,"KEYBOARD + MOUSE",sc,BLUE);
 unsigned panel_y=top_h+22;
 unsigned panel_h=compact?170:254;
 rect(margin,panel_y,w-2*margin,2,BLUE);
 rect(margin,panel_y+panel_h,w-2*margin,2,BLUE);
 rect(margin,panel_y,2,panel_h,BLUE);
 rect(w-margin-2,panel_y,2,panel_h,BLUE);
 unsigned lx=margin+14, yy=panel_y+13;
 label_at(lx,yy,"MC-8 NATIVE OS X FINAL",sc,WHITE);
 yy+=compact?23:32;
 label_at(lx,yy,"KERNEL: X86-32 C + ASM",sc,BLUE);yy+=compact?17:24;
 label_at(lx,yy,"BOOTLOADER: BIOS",sc,WHITE);yy+=compact?17:24;
 label_at(lx,yy,"MEMORY MAP:",sc,WHITE);
 label_at(lx+ (compact?145:230),yy,region_count?"DETECTED":"UNAVAILABLE",sc,region_count?GREEN:BLUE);
 yy+=compact?17:24;
 label_at(lx,yy,"FRAMEBUFFER:",sc,WHITE);
 label_at(lx+(compact?145:230),yy,"READY",sc,GREEN);yy+=compact?17:24;
 label_at(lx,yy,"KEYBOARD: PS/2 + IRQ",sc,WHITE);yy+=compact?17:24;
 label_at(lx,yy,"FILESYSTEM: RAMFS",sc,WHITE);
 if(w>=1050){
  unsigned right=w/2+35;
  rect(w/2,panel_y+12,2,panel_h-25,BLUE);
  label_at(right,panel_y+13,"V10 FEATURES",sc,BLUE);
  const char *features[]={"[+] NATIVE KERNEL AND TERMINAL","[+] KEYBOARD AND TIMER IRQ","[+] PHYSICAL MEMORY ALLOCATOR","[+] SNAPSHOT FILESYSTEM","[+] COOPERATIVE JOB MODEL","[+] FRAMEBUFFER GRAPHICS","[+] FIVE BUILT-IN APPS","[+] SYSTEM DIAGNOSTICS"};
  for(unsigned i=0;i<8;i++)label_at(right,panel_y+45+i*(compact?17:24),features[i],sc,i%2?WHITE:GREEN);
 }
 unsigned bottom=panel_y+panel_h+15;
 label_at(margin+12,bottom,"TYPE HELP FOR AVAILABLE COMMANDS",sc,WHITE);
 rect(margin,bottom+(compact?18:28),w-2*margin,2,BLUE);
 text_top=bottom+(compact?37:51);text_left=margin+5;text_scale=compact?1:2;col=0;row=0;hist_line=0;hist_col=0;scroll_offset=0;history_len[0]=0;
 color_print("MC-8 X FINAL> ",BLUE);
}
/* V9.2 diagnostic HUD. It draws directly to the guest framebuffer, independently
   of the command parser. Counters are observational, not proof of host delivery. */
static void hud_text(unsigned x,unsigned y,const char *s,uint32_t color){
 for(unsigned i=0;s[i]&&x+i*7+6<fb->width;i++)draw_glyph(x+i*7,y,s[i],1,color);
}
static void hud_number(unsigned x,unsigned y,U64 n,uint32_t color){
 char b[24];unsigned i=0;do{b[i++]=(char)('0'+n%10);n/=10;}while(n&&i<23);
 for(unsigned j=0;j<i;j++)draw_glyph(x+j*7,y,b[i-j-1],1,color);
}
static void hud_update(void){
 if(!fb||fb->width<390||fb->height<260)return;
 unsigned x=(unsigned)fb->width-384,y=(unsigned)fb->height-118;
 rect(x,y,380,114,0x101725);rect(x,y,380,2,BLUE);
 hud_text(x+8,y+7,"MC-8 V10 EXECUTION + INPUT",BLUE);
 hud_text(x+8,y+24,"IRQ1",WHITE);hud_number(x+91,y+24,keyboard_irqs,GREEN);
 hud_text(x+193,y+24,"POLL",WHITE);hud_number(x+275,y+24,polled_keys,GREEN);
 hud_text(x+8,y+39,"RECEIVED",WHITE);hud_number(x+91,y+39,received_scancodes,GREEN);
 hud_text(x+193,y+39,"LAST",WHITE);hud_number(x+275,y+39,last_scancode,GREEN);
 hud_text(x+8,y+54,"CONSUMED",WHITE);hud_number(x+91,y+54,consumed_scancodes,GREEN);
 hud_text(x+193,y+54,"CHARS",WHITE);hud_number(x+275,y+54,decoded_chars,GREEN);
 hud_text(x+8,y+69,"QUEUE",WHITE);hud_number(x+91,y+69,(key_head-key_tail)&127u,GREEN);
 hud_text(x+193,y+69,"DROPPED",WHITE);hud_number(x+275,y+69,dropped_keys,GREEN);
 hud_text(x+8,y+86,"HEARTBEAT",WHITE);hud_number(x+91,y+86,heartbeat,GREEN);
 hud_text(x+193,y+86,"CHECKS",WHITE);hud_number(x+275,y+86,poll_checks,GREEN);
 hud_text(x+8,y+101,"TIMER",WHITE);hud_number(x+91,y+101,timer_ticks,GREEN);
}
static void print_num(U64 n){char b[24];unsigned i=0;do{b[i++]=(char)('0'+n%10);n/=10;}while(n&&i<23);while(i)putc(b[--i]);}

/* V9 alpha: cooperative native tasks with separate stacks and saved callee-saved
   CPU state. This is real stack switching, NOT timer preemption or user mode. */
struct mc_context { uint32_t rsp,rbx,rbp,esi,edi; };
extern void mc_switch(struct mc_context *from, struct mc_context *to);
static struct mc_context shell_ctx, worker_ctx[2];
static uint8_t worker_stacks[2][8192] __attribute__((aligned(16)));
static volatile U64 worker_runs[2];
static volatile unsigned worker_done[2];
static unsigned current_worker;
static void worker_entry(void){
 unsigned id=current_worker;
 for(unsigned n=0;n<8;n++){
  worker_runs[id]++;
  mc_switch(&worker_ctx[id], &shell_ctx);
 }
 worker_done[id]=1;
 mc_switch(&worker_ctx[id], &shell_ctx);
 for(;;)__asm__ volatile("hlt");
}
static void worker_init(unsigned id){
 uintptr_t top=(uintptr_t)&worker_stacks[id][sizeof(worker_stacks[id])];
 top &= ~(uintptr_t)15;
 top-=4;
 *(uint32_t*)top=(U64)(uintptr_t)worker_entry;
 worker_ctx[id]=(struct mc_context){0};
 worker_ctx[id].rsp=(U64)top;
 worker_runs[id]=0;worker_done[id]=0;
}
static void __attribute__((unused)) task_demo(void){
 worker_init(0);worker_init(1);
 for(unsigned step=0;step<16;step++){
  unsigned id=step&1u;
  current_worker=id;
  mc_switch(&shell_ctx,&worker_ctx[id]);
 }
 print("NATIVE STACK SWITCH TASK A: ");print_num(worker_runs[0]);
 print(" TASK B: ");print_num(worker_runs[1]);print("\n");
}
/* V10.0 ALPHA: one opt-in stack switch, with an explicit yield back to shell.
   No task is scheduled by an interrupt. Worker never returns normally. */
static volatile unsigned single_stage=0;
static void __attribute__((noreturn)) single_worker_entry(void){
 single_stage=1;
 mc_switch(&worker_ctx[0], &shell_ctx);
 /* If resumed unexpectedly, yield again instead of returning into garbage. */
 for(;;){single_stage=3;mc_switch(&worker_ctx[0], &shell_ctx);}
}
static void single_worker_init(void){
 uintptr_t top=(uintptr_t)&worker_stacks[0][sizeof(worker_stacks[0])];
 top &= ~(uintptr_t)15;
 top-=4;
 *(uint32_t*)top=(U64)(uintptr_t)single_worker_entry;
 worker_ctx[0]=(struct mc_context){0};
 worker_ctx[0].rsp=(U64)top;
 single_stage=0;
}
static void single_switch_test(void){
 print("TASKSTEP V10.0 ALPHA: PREPARING SINGLE SWITCH\n");
 single_worker_init();
 /* Preserve caller interrupt state; timer IRQ must not interrupt a transition. */
 uint32_t flags;
 __asm__ volatile("pushfl; popl %0; cli":"=r"(flags)::"memory");
 mc_switch(&shell_ctx,&worker_ctx[0]);
 __asm__ volatile("pushl %0; popfl"::"r"(flags):"memory","cc");
 if(single_stage==1){print("TASK A: ENTERED\nTASK A: RETURNING\nCONTEXT RESTORED\n");}
 else {print("TASKSTEP FAILED: INVALID RETURN STAGE\n");}
}
/* Fixed-capacity RAM filesystem with optional disk snapshots. */
#define MC_FILES 16
#define MC_NAME 64
#define MC_DATA 8192
static struct {char name[MC_NAME];char data[MC_DATA];unsigned used;} ramfiles[MC_FILES];
static int str_eq(const char*a,const char*b){while(*a&&*b){if(*a++!=*b++)return 0;}return *a==*b;}
static int ram_index(const char *name){for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&str_eq(ramfiles[i].name,name))return (int)i;return -1;}
static int valid_path(const char *s){unsigned n=0,part=0;while(*s){char c=*s++;if(++n>=MC_NAME)return 0;if(c=='/'){if(!part)return 0;part=0;}else {if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return 0;part++;}}return part!=0;}
static void ram_list(void){print("RAM FILES:\n");for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){print("  ");print(ramfiles[i].name);print("\n");}}
static void ram_touch(const char *name){
 if(!valid_path(name)){print("USAGE: TOUCH NAME\n");return;}
 if(ram_index(name)>=0){print("FILE EXISTS\n");return;}
 unsigned len=0;while(name[len])len++;
 if(len>=MC_NAME){print("NAME TOO LONG\n");return;}
 for(unsigned i=0;i<MC_FILES;i++)if(!ramfiles[i].used){ramfiles[i].used=1;for(unsigned j=0;j<=len;j++)ramfiles[i].name[j]=name[j];ramfiles[i].data[0]=0;print("CREATED\n");return;}
 print("RAM FS FULL\n");
}
static void ram_append(const char *args){char name[MC_NAME];unsigned n=0;while(args[n]&&args[n]!=' '&&n<MC_NAME-1){name[n]=args[n];n++;}name[n]=0;int i=ram_index(name);if(i<0||args[n]!=' '){print("APPEND FAILED\n");return;}unsigned j=0,k=0;while(ramfiles[i].data[j])j++;while(args[n+1+k])k++;if(k>=MC_DATA-j){print("FILE FULL\n");return;}for(unsigned t=0;t<=k;t++)ramfiles[i].data[j+t]=args[n+1+t];print("APPENDED\n");}
static void ram_cat(const char *name){int i=ram_index(name);if(i<0){print("NOT FOUND\n");return;}print(ramfiles[i].data);print("\n");}
static void ram_write(const char *args){
 char name[MC_NAME];unsigned n=0;
 while(args[n]&&args[n]!=' '&&n<MC_NAME-1){name[n]=args[n];n++;}
 name[n]=0;int i=ram_index(name);if(i<0){print("NOT FOUND (TOUCH FIRST)\n");return;}
 if(args[n]!=' '){print("USAGE: WRITE NAME TEXT\n");return;} const char *v=args+n+1;
 unsigned j=0;while(v[j]&&j<MC_DATA-1){ramfiles[i].data[j]=v[j];j++;}
 ramfiles[i].data[j]=0;print("WRITTEN\n");
}

#include "persist.inc"

/* V10 Alpha: bounded scheduler-model diagnostics. No unsafe stack switches in this path. */
static unsigned v10_turn=0;
static unsigned v10_steps[2]={0,0};
static unsigned v10_done[2]={0,0};
static void v10_schedstep(void){
 unsigned id=v10_turn++ & 1u;
 if(v10_done[id]){print("TASK ALREADY COMPLETE\n");return;}
 v10_steps[id]++;
 if(v10_steps[id]>=8)v10_done[id]=1;
 print("SCHEDSTEP TASK ");print(id?"B":"A");print(" STEP ");print_num(v10_steps[id]);print("/8\n");
}
static void v10_schedstat(void){
 print("MC-8 V10 ALPHA SCHEDULER MODEL\nTASK A: ");print_num(v10_steps[0]);
 print(v10_done[0]?" COMPLETE\n":" READY\n");
 print("TASK B: ");print_num(v10_steps[1]);
 print(v10_done[1]?" COMPLETE\n":" READY\n");
 print("NATIVE CONTEXT SWITCH: SINGLE OPT-IN TASKSTEP ONLY\n");
}
static void v10_schedreset(void){v10_turn=0;for(unsigned i=0;i<2;i++){v10_steps[i]=0;v10_done[i]=0;}print("SCHEDULER MODEL RESET\n");}

/* V10 Beta 1: safe cooperative task jobs, executed on the shell stack.
   This is a stepping-stone; it is NOT independent CPU context switching. */
static unsigned beta_jobs[2]={0,0};
static unsigned beta_next=0;
static unsigned beta_rounds=0;
static void beta_run(void){
 unsigned id=beta_next++ & 1u;
 if(beta_jobs[id]>=8){id^=1u;if(beta_jobs[id]>=8){print("ALL JOBS FINISHED\n");return;}}
 beta_jobs[id]++;beta_rounds++;
 print("JOB ");print(id?"B":"A");print(" EXECUTED ");print_num(beta_jobs[id]);print("/8\n");
}
static void beta_status(void){
 print("V10 BETA 1 COOPERATIVE JOBS (SHELL STACK)\nA: ");print_num(beta_jobs[0]);
 print("/8 B: ");print_num(beta_jobs[1]);print("/8 ROUNDS: ");print_num(beta_rounds);print("\n");
}
void kmain(void);
void kmain(void);
static char line[80];static unsigned llen=0;static unsigned shift_down=0,caps_lock=0,caps_pressed=0;
/* Beta 2: native framebuffer graphics demonstration; no external GPU driver. */
static U64 graphics_runs=0;
static void beta2_graphics(void){
 if(!fb || fb->bpp!=32){print("GRAPHICS UNAVAILABLE: NEED 32-BIT FRAMEBUFFER\n");return;}
 unsigned w=(unsigned)fb->width,h=(unsigned)fb->height;
 if(w<160 || h<120){print("GRAPHICS UNAVAILABLE: FRAMEBUFFER TOO SMALL\n");return;}
 unsigned x=w/8,y=h/4,bw=w/2,bh=h/3;
 rect(x,y,bw,bh,0x113355);
 rect(x+4,y+4,bw-8,5,BLUE);
 rect(x+8,y+20,bw/3,bh/3,GREEN);
 rect(x+12+bw/3,y+20,bw/3,bh/3,0x7744cc);
 graphics_runs++;
 print("NATIVE FRAMEBUFFER RECTANGLES DRAWN; USE CLEAR TO RESET\n");
}
static void beta2_graphics_status(void){
 print("GRAPHICS: ");print(fb?"FRAMEBUFFER AVAILABLE\n":"NO FRAMEBUFFER\n");
 if(fb){print("WIDTH: ");print_num(fb->width);print(" HEIGHT: ");print_num(fb->height);print(" BPP: ");print_num(fb->bpp);print("\n");}
 print("DRAW OPERATIONS: ");print_num(graphics_runs);print("\n");
}
static void beta2_storage_status(void){
 print(diskready?"STORAGE: MC8 SNAPSHOT DISK READY\n":"STORAGE: RAM ONLY\n");
 print("SAVED GENERATION: ");print_num(diskgen);print("\nUSE SAVE TO COMMIT FILES\n");
}
/* V10 Beta 3: built-in kernel applications and service dispatch.
   Launcher dispatches isolated report executables in X FINAL. */
static U64 app_launches=0;
static void app_list(void){
 print("ISOLATED DESKTOP APPLICATIONS\n");
 print(" monitor - kernel and timer status\n");
 print(" files   - RAM filesystem listing\n");
 print(" memory  - allocator and paging report\n");
 print(" graphics - framebuffer demonstration\n");
 print(" jobs    - cooperative job statistics\n");
 print("USAGE: app <name>\n");
}
static void app_launch(const char *name);
static unsigned cx,cy,cvalid,clicks;
static uint32_t cursor_saved[12][8];
static volatile uint32_t *cursor_addr(unsigned x,unsigned y){return (volatile uint32_t*)((uint8_t*)fb->address+y*fb->pitch+x*4);}
static void cursor_hide(void){if(!cvalid)return;for(unsigned y=0;y<12;y++)for(unsigned x=0;x<8;x++)if(cx+x<fb->width&&cy+y<fb->height)*cursor_addr(cx+x,cy+y)=cursor_saved[y][x];cvalid=0;}
static void cursor_show(void){if(!mouse_ready)return;cx=mx;cy=my;for(unsigned y=0;y<12;y++)for(unsigned x=0;x<8;x++)if(cx+x<fb->width&&cy+y<fb->height){cursor_saved[y][x]=*cursor_addr(cx+x,cy+y);if(x<=y/2)pixel(cx+x,cy+y,x==0||x==y/2?0x299aff:0xffffff);}cvalid=1;}
static const char *desktop_apps[]={"monitor","files","memory","graphics","jobs"};
static const char *desktop_labels[]={"F1 monitor","F2 files","F3 memory","F4 graphics","F5 jobs"};
static void desktop_bar(void){if(!bar_dirty)return;bar_dirty=0;unsigned y=fb->width<1100?88:129;for(unsigned i=0;i<5;i++){rect(12+i*150,y,142,18,0x182a40);label_at(18+i*150,y+5,desktop_labels[i],1,WHITE);}}
static void service_status(void){
 print("MC-8 V10 ULTIMATE KERNEL SERVICES\n");
 print("DISPLAY: ");print(fb?"READY\n":"MISSING\n");
 print("INPUT: PS/2 IRQ + POLLING\n");
 beta2_storage_status();
 print("SCHEDULER: SHELL-STACK JOBS\n");
 print("APPLICATION LAUNCHES: ");print_num(app_launches);print("\n");
 print("USER-MODE EXECUTION: BOUNDED RING3 JOBS\n");
}
static unsigned desktop_session, desktop_output;
#include "user.inc"
#include "sched16.inc"
#include "exec17.inc"
#include "elf32.inc"
#include "fs3.inc"
#include "desktop4.inc"
static void desktop_click(void){for(unsigned n=0;n<31;n++){int x,y;__asm__ volatile("cli" ::: "memory");if(click_tail==click_head){__asm__ volatile("sti" ::: "memory");break;}x=click_queue[click_tail].x;y=click_queue[click_tail].y;click_tail=(click_tail+1)&31;__asm__ volatile("sti" ::: "memory");unsigned by=fb->width<1100?88:129;if(y>=by&&y<by+18&&x>=12&&x<762){unsigned i=(x-12)/150;if(i<5&&(x-12)%150<142){clicks++;app_launch(desktop_apps[i]);}}}}

static void mouse_stat(void){print(mouse_ready?"PS2 MOUSE READY ":"PS2 MOUSE NOT READY ");print_num(mx);print(" ");print_num(my);print(" IRQ12 ");print_num(mouse_irqs);print(" PACKETS ");print_num(mpackets);print(" CLICKS ");print_num(clicks);print(" PRESSES ");print_num(click_received);print(" DROPPED ");print_num(click_dropped);print("\n");}
#include "recovery5.inc"
#include "resident.inc"
#include "vmprobe.inc"
static void command(void){line[llen]=0;for(unsigned i=0;i<llen&&line[i]!=' ';i++)if(line[i]>='A'&&line[i]<='Z')line[i]+=32;print("\n");if(llen==0){}else if(line[0]=='h'&&line[1]=='e'&&line[2]=='l'&&line[3]=='p'&&line[4]==0)color_print("AVAILABLE COMMANDS\n",BLUE),print("HELP CLEAR INFO MEM UPTIME HEALTH IRQSTATS\nAPPS APP <NAME> LS TOUCH CAT WRITE APPEND RM SAVE\nDISKSTAT FS3STAT EXEC <FILE> ELF <FILE> INSTALLDEMO\nRUN <FILE> STOP PS JOBS KILL <PID> MEMMAP <PID> SELFTEST VMPROBE MOUSE DESKTOPSTAT SERIAL\nGFXDEMO SERVICES\nRECOVERY RECOVERLOAD RECOVERYEXIT ECHO REBOOT\nF1-F5 APPS; PAGE UP/DOWN HISTORY\n");else if(line[0]=='c'&&line[1]=='l'&&line[2]=='e'&&line[3]=='a'&&line[4]=='r'&&line[5]==0)boot_banner();else if(line[0]=='i'&&line[1]=='n'&&line[2]=='f'&&line[3]=='o'&&line[4]==0)print("MC8 NATIVE X FINAL X86-32 BIOS\n");else if(line[0]=='m'&&line[1]=='e'&&line[2]=='m'&&line[3]==0){print("USABLE MEMORY KIB: ");print_num(usable_kib);print("\nREGIONS: ");print_num(region_count);print("\nALLOCATOR REGION KIB: ");print_num(chosen_region_bytes/1024);print("\nALLOCATED PAGES: ");print_num(allocated_pages);print("\n");}else if(line[0]=='a'&&line[1]=='l'&&line[2]=='l'&&line[3]=='o'&&line[4]=='c'&&line[5]==0){void *p=alloc_page();if(p){if(last_alloc)free_page(last_alloc);last_alloc=p;}print(p?"ALLOCATED PAGE. TOTAL: ":"OUT OF PAGES\n");if(p){print_num(allocated_pages);print("\n");}}
else if(line[0]=='f'&&line[1]=='r'&&line[2]=='e'&&line[3]=='e'&&line[4]==0){if(free_page(last_alloc)){last_alloc=0;print("FREED LAST PAGE\n");}else print("NO PAGE TO FREE\n");}
else if(line[0]=='t'&&line[1]=='i'&&line[2]=='c'&&line[3]=='k'&&line[4]=='s'&&line[5]==0){print("TIMER TICKS: ");print_num(timer_ticks);print("\n");}
else if(line[0]=='u'&&line[1]=='p'&&line[2]=='t'&&line[3]=='i'&&line[4]=='m'&&line[5]=='e'&&line[6]==0){print("UPTIME SECONDS APPROX: ");print_num(timer_ticks/100);print("\n");}
else if(str_eq(line,"jobstat")){beta_status();}
else if(str_eq(line,"vmprobe")){vmprobe();}
else if(str_eq(line,"apps")){app_list();}
else if(str_eq(line,"serial")){print("COM1 115200 8N1: ");print(serial_ready?"DETECTED\n":"ABSENT\n");print("TX BYTES: ");print_num(serial_tx);print(" RX BYTES: ");print_num(serial_rx);print(" TX DROPS: ");print_num(serial_dropped);print(" RX ERRORS: ");print_num(serial_errors);print("\n");}
else if(str_eq(line,"mouse")||str_eq(line,"desktopstat")){mouse_stat();desktop_stat();}
else if(str_eq(line,"recovery")){recovery_mode=1;recovery_status();}
else if(str_eq(line,"recoverload")){if(recovery_mode)recover_load();else print("ENTER RECOVERY FIRST\n");}
else if(str_eq(line,"recoveryexit")){recovery_mode=0;print("RECOVERY EXIT\n");}
else if(str_eq(line,"fs3stat")){fs3stat();}
else if(str_eq(line,"installdemo")){install_demo();resident_demo();}
else if(line[0]=='e'&&line[1]=='l'&&line[2]=='f'&&line[3]==' '){disk_elf(line+4);}
else if(line[0]=='a'&&line[1]=='p'&&line[2]=='p'&&line[3]=='e'&&line[4]=='n'&&line[5]=='d'&&line[6]==' '){ram_append(line+7);}
else if(str_eq(line,"execstat")){execstat17();}
else if(line[0]=='e'&&line[1]=='x'&&line[2]=='e'&&line[3]=='c'&&line[4]==' '){exec17(line+5);}
else if(str_eq(line,"userstat")){print("RING3 PRIVATE ADDRESS SPACES; BOUNDED JOBS; SYSCALLS: ");print_num(ucalls);print("\n");}
else if(str_eq(line,"services")){service_status();}
else if(line[0]=='a'&&line[1]=='p'&&line[2]=='p'&&line[3]==' ' ){app_launch(line+4);}
else if(str_eq(line,"gfxdemo")){beta2_graphics();}
else if(str_eq(line,"gfxstat")){beta2_graphics_status();}
else if(str_eq(line,"storagestat")){beta2_storage_status();}
else if(str_eq(line,"schedstat")){v10_schedstat();}
else if(line[0]=='t'&&line[1]=='a'&&line[2]=='s'&&line[3]=='k'&&line[4]=='s'&&line[5]==0){print("TIMER DEMO TASK A: ");print_num(task_steps[0]);print(" B: ");print_num(task_steps[1]);print("\n");}
else if(str_eq(line,"save")){if(recovery_mode)print("RECOVERY: SAVE DISABLED\n");else disksave();}
else if(str_eq(line,"diskstat")){beta2_storage_status();}
else if(line[0]=='r'&&line[1]=='m'&&line[2]==' '){int i=ram_index(line+3);if(i<0)print("NOT FOUND\n");else{for(unsigned j=0;j<sizeof ramfiles[i];j++)((uint8_t*)&ramfiles[i])[j]=0;print("REMOVED; SAVE TO COMMIT\n");}}
else if(str_eq(line,"ls")){ram_list();}
else if(line[0]=='t'&&line[1]=='o'&&line[2]=='u'&&line[3]=='c'&&line[4]=='h'&&line[5]==' '){ram_touch(line+6);}
else if(line[0]=='c'&&line[1]=='a'&&line[2]=='t'&&line[3]==' '){ram_cat(line+4);}
else if(line[0]=='w'&&line[1]=='r'&&line[2]=='i'&&line[3]=='t'&&line[4]=='e'&&line[5]==' '){ram_write(line+6);}
else if(line[0]=='p'&&line[1]=='a'&&line[2]=='g'&&line[3]=='i'&&line[4]=='n'&&line[5]=='g'&&line[6]==0){U64 pa=0;print("KERNEL ADDRESS MAPPED: ");print(translate((U64)(uintptr_t)&kmain,&pa)?"YES\n":"NO\n");print("CR3 TABLE PHYS: ");print_num(read_cr3());print("\n");}
else if(str_eq(line,"selftest")){selftest_all();}
else if(line[0]=='r'&&line[1]=='u'&&line[2]=='n'&&line[3]==' '){resident_start(line+4);}
else if(str_eq(line,"stop")){resident_stop();}
else if(str_eq(line,"ps")||str_eq(line,"jobs")){resident_status();}
else if(line[0]=='k'&&line[1]=='i'&&line[2]=='l'&&line[3]=='l'&&line[4]==' '){resident_pid(line+5,1);}
else if(line[0]=='m'&&line[1]=='e'&&line[2]=='m'&&line[3]=='m'&&line[4]=='a'&&line[5]=='p'&&line[6]==' '){resident_pid(line+7,0);}
else if(line[0]=='h'&&line[1]=='e'&&line[2]=='a'&&line[3]=='l'&&line[4]=='t'&&line[5]=='h'&&line[6]==0){
 U64 pa=0;print("MC8 V10.0 ALPHA KEYBOARD HEALTH CHECK\nFRAMEBUFFER: ");print(fb?"READY\n":"MISSING\n");
 print("HHDM: ");print(hhdm_offset?"PRESENT\n":"MISSING\n");
 print("FREE REGION KIB: ");print_num(chosen_region_bytes/1024);print("\nKERNEL MAPPED: ");print(translate((U64)(uintptr_t)&kmain,&pa)?"YES\n":"NO\n");
 print("IRQ TIMER TICKS: ");print_num(timer_ticks);print("\n");
}
else if(line[0]=='i'&&line[1]=='r'&&line[2]=='q'&&line[3]=='s'&&line[4]=='t'&&line[5]=='a'&&line[6]=='t'&&line[7]=='s'&&line[8]==0){
 print("HEARTBEAT: ");print_num(heartbeat);print("\nPOLL CHECKS: ");print_num(poll_checks);print("\nTIMER IRQ: ");print_num(timer_ticks);print("\nKEYBOARD IRQ: ");print_num(keyboard_irqs);print("\nKEYS DROPPED: ");print_num(dropped_keys);print("\nPOLLED SCANCODES: ");print_num(polled_keys);print("\nLAST SCANCODE: ");print_num(last_scancode);print("\n");
}
else if(line[0]=='h'&&line[1]=='e'&&line[2]=='a'&&line[3]=='p'&&line[4]==0){void *p=alloc_page();if(p)free_page(p);print(p?"HEAP PROBE PASSED (PAGE RELEASED)\n":"HEAP ALLOCATION FAILED\n");}
else if(line[0]=='e'&&line[1]=='c'&&line[2]=='h'&&line[3]=='o'&&line[4]==' '){print(line+5);print("\n");}else if(line[0]=='r'&&line[1]=='e'&&line[2]=='b'&&line[3]=='o'&&line[4]=='o'&&line[5]=='t'&&line[6]==0){outb(0x64,0xfe);print("REBOOT REQUESTED\n");}else print("UNKNOWN COMMAND - TYPE HELP\n");llen=0;color_print("mc8> ",BLUE);}
/* Serial and PS/2 share the existing bounded command line. */
static void serial_poll(void){
 static unsigned last_cr;
 if(!serial_ready)return;
 for(unsigned n=0;n<32;n++){
  unsigned status=inb(0x3fd);if(!(status&1))break;
  unsigned c=inb(0x3f8);serial_rx++;
  if(status&0x1e){serial_errors++;continue;}
  if(c=='\n' && last_cr){last_cr=0;continue;}
  last_cr=(c=='\r');
  if(c=='\r'||c=='\n'){command();continue;}
  if(c==8||c==127){if(llen){llen--;history_backspace();serial_text("\b \b");}continue;}
  if(c>=32&&c<=126&&llen<sizeof(line)-1){line[llen++]=(char)c;putc((char)c);}
 }
}
static const char keys[128]={ [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',[0x07]='6',[0x08]='7',[0x09]='8',[0x0a]='9',[0x0b]='0',[0x0c]='-',[0x0d]='=',[0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',[0x1e]='a',[0x1f]='s',[0x20]='d',[0x21]='f',[0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',[0x2c]='z',[0x2d]='x',[0x2e]='c',[0x2f]='v',[0x30]='b',[0x31]='n',[0x32]='m',[0x1a]='[',[0x1b]=']',[0x27]=';',[0x28]=39,[0x29]=96,[0x2b]=92,[0x33]=',',[0x34]='.',[0x35]='/',[0x39]=' '};
static const char shifted[128]={[2]='!',[3]='@',[4]='#',[5]='$',[6]='%',[7]='^',[8]='&',[9]='*',[10]='(',[11]=')',[12]='_',[13]='+',[26]='{',[27]='}',[39]=':',[40]=34,[41]='~',[43]='|',[51]='<',[52]='>',[53]='?'};
void kmain(void);
void kmain(void){
 if(base_rev[2]!=0){serial_text("BOOT ERROR: revision\n");for(;;)__asm__ volatile("pause");}
 volatile struct fb_response *r=fb_req.response;
 if(!r||!r->count||!r->items){serial_text("BOOT ERROR: framebuffer missing\n");for(;;)__asm__ volatile("pause");}
 fb=r->items[0];if(!fb||fb->bpp!=32)for(;;)__asm__ volatile("pause");
 volatile struct hhdm_response *h=hhdm_req.response;
 if(h)hhdm_offset=h->offset;
 volatile struct mmap_response *m=map_req.response;
 if(m){region_count=m->count;for(U64 i=0;i<m->count;i++){
   struct mmap_entry *e=m->entries[i];if(e->type!=0)continue;
   usable_kib+=e->length/1024;
   U64 start=(e->base+4095ULL)&~4095ULL;
   U64 finish=(e->base+e->length)&~4095ULL;
   if(finish>DIRECT_LIMIT)finish=DIRECT_LIMIT;
   if(h&&finish>start&&finish-start>chosen_region_bytes){next_page=start;end_page=finish;chosen_region_bytes=finish-start;}
 }}
 for(unsigned i=0;i<32;i++)set_gate(i,exception_entry);
 set_gate(14,page_fault_entry);
 struct idtr early={(uint16_t)(sizeof(idt)-1),(uint32_t)idt};
 __asm__ volatile("lidt %0"::"m"(early):"memory");
 if(!paging_init()){serial_text("PAGING SETUP FAILED; HALTED\n");for(;;)__asm__ volatile("cli; hlt");}
 serial_text("V14 PAGING ACTIVE; CR0.WP ACTIVE\n");
 serial_text("Framebuffer and memory map initialized\n");
 boot_banner();
 hud_update();
 /* Drain stale controller output before enabling IRQ1. */
 for(unsigned n=0;n<32 && (inb(0x64)&1u);n++)(void)inb(0x60);
 /* V9.5: enable PIT IRQ0 only, retain V9.4 PS/2 polling and no task switching. */
 mouse_w=fb->width;mouse_h=fb->height;mouse_init();
 timer_keyboard_init();
 user_init();
 diskload();
 beta2_storage_status();
 color_print("IRQ0 + IRQ1 ACTIVE; IRQ12 MOUSE\n",GREEN);
 U64 last_hud_heartbeat=~0ULL;
 for(;;){
 cursor_hide();
 heartbeat++;
 if((heartbeat>>15)!=last_hud_heartbeat){last_hud_heartbeat=heartbeat>>15;hud_update();}
 /* Polling fallback: do not sleep indefinitely when the guest PS/2 IRQ is absent. */
 __asm__ volatile("cli" ::: "memory");poll_keyboard();__asm__ volatile("sti" ::: "memory");
 serial_poll();
 resident_step();
 desktop_click();desktop_bar();
 if(key_tail==key_head){cursor_show();if(!(inb(0x21)&1))__asm__ volatile("sti; hlt" ::: "memory");continue;}
 uint8_t scan=key_queue[key_tail];key_tail=(key_tail+1)&127u;consumed_scancodes++;last_consumed=scan;hud_update();
 if(scan==0xe0){extended_key=1;continue;}
 if(extended_key){extended_key=0;if(scan==0x49){scroll_page(1);hud_update();}else if(scan==0x51){scroll_page(-1);hud_update();}continue;}
 if(scan>=0x3b&&scan<=0x3f){app_launch(desktop_apps[scan-0x3b]);continue;}
 if(scan==0x2a||scan==0x36){shift_down|=scan==0x2a?1:2;continue;}if(scan==0xaa||scan==0xb6){shift_down&=~(scan==0xaa?1u:2u);continue;}if(scan==0x3a){if(!caps_pressed)caps_lock=!caps_lock;caps_pressed=1;continue;}if(scan==0xba){caps_pressed=0;continue;}if(scan&0x80)continue;if(scan==0x1c){command();continue;}
 if(scan==0x0e){if(llen){llen--;history_backspace();serial_text("\b \b");}continue;}
 if(scan<128&&keys[scan]&&llen<sizeof(line)-1){char c=keys[scan];if(c>='a'&&c<='z'&&((!!shift_down)^caps_lock))c=(char)(c-'a'+'A');if(shift_down&&shifted[scan])c=shifted[scan];line[llen++]=c;decoded_chars++;putc(c);hud_update();}
 }
}

/* Offline BIOS adapter: translate VBE/E820 into the existing kernel interface. */
static struct framebuffer offline_fb;
static struct framebuffer *offline_fbp=&offline_fb;
static struct fb_response offline_fr={0,1,&offline_fbp};
static struct hhdm_response offline_hr={0,0};
static struct mmap_entry offline_entries[128];
static struct mmap_entry *offline_ptrs[128];
static struct mmap_response offline_mr={0,0,offline_ptrs};
struct bios_mem { U64 base,length; uint32_t type,attr; } __attribute__((packed));
void offline_main(void){
 serial_init();serial_text("MC8 V14: 32-bit kernel entry\n");
 volatile uint8_t *v=(void*)0x700;
 offline_fb.address=(void*)(uintptr_t)*(volatile uint32_t*)(v+40);
 offline_fb.width=*(volatile uint16_t*)(v+18); offline_fb.height=*(volatile uint16_t*)(v+20);
 offline_fb.pitch=*(volatile uint16_t*)(v+16); offline_fb.bpp=32;
 unsigned m=31;if(*(volatile uint16_t*)0x504>=0x300 && *(volatile uint16_t*)(v+50) && v[54]&&v[56]&&v[58]){offline_fb.pitch=*(volatile uint16_t*)(v+50);m=54;} offline_fb.red_mask_size=v[m];offline_fb.red_mask_shift=v[m+1];offline_fb.green_mask_size=v[m+2];offline_fb.green_mask_shift=v[m+3];offline_fb.blue_mask_size=v[m+4];offline_fb.blue_mask_shift=v[m+5];if(offline_fb.pitch%4||offline_fb.pitch<offline_fb.width*4||offline_fb.red_mask_size>8||offline_fb.green_mask_size>8||offline_fb.blue_mask_size>8||offline_fb.red_mask_shift>24||offline_fb.green_mask_shift>24||offline_fb.blue_mask_shift>24){serial_text("INVALID VBE FORMAT\n");for(;;)__asm__ volatile("cli; hlt");}
 volatile struct bios_mem *e=(void*)0x900;
 unsigned n=*(volatile uint16_t*)0x8f0;
 for(unsigned i=0;i<n && i<128;i++){
 U64 a=e[i].base,b=a+e[i].length;
 if(e[i].type!=1 || b<=0x400000 || a>=0x100000000ULL)continue;
 if(a<0x400000)a=0x400000;if(b>0x100000000ULL)b=0x100000000ULL;
 unsigned j=offline_mr.count++;offline_entries[j]=(struct mmap_entry){a,b-a,0};offline_ptrs[j]=&offline_entries[j];
 }
 base_rev[2]=0;fb_req.response=&offline_fr;hhdm_req.response=&offline_hr;map_req.response=&offline_mr;kmain();
}
/* Freestanding unsigned division helpers for i386. */
uint64_t __udivmoddi4(uint64_t n,uint64_t d,uint64_t *r){uint64_t q=0,t=0;for(int i=63;i>=0;i--){unsigned carry=t>>63;t=(t<<1)|((n>>i)&1);if(carry||t>=d){t-=d;q|=1ULL<<i;}}if(r)*r=t;return q;}
uint64_t __udivdi3(uint64_t n,uint64_t d){return __udivmoddi4(n,d,0);}
