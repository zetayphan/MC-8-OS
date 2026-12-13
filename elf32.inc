/* Bounded multi-page ELF32/i386 ET_EXEC loader. */
static uint32_t e32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned e16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int elf_load(const uint8_t *b,unsigned n,struct uproc *p){
 if(n<52||e32(b)!=0x464c457f||b[4]!=1||b[5]!=1||b[6]!=1||e16(b+16)!=2||e16(b+18)!=3||e32(b+20)!=1||e16(b+40)!=52||e16(b+42)!=32)return 0;
 unsigned off=e32(b+28),cnt=e16(b+44),entry=e32(b+24),valid=0,total=0;
 if(!cnt||cnt>16||off<52||off>n||cnt>(n-off)/32||!uinit(p))return 0;
 for(unsigned i=0;i<cnt;i++){const uint8_t *h=b+off+i*32;unsigned f=e32(h+4),v=e32(h+8),sz=e32(h+16),mem=e32(h+20),flags=e32(h+24),align=e32(h+28);
 if(e32(h)!=1||f>n||sz>n-f||sz>mem||!mem||v<UBASE||v-UBASE>=0x3fc000||mem>0x3fc000-(v-UBASE)||(flags!=5&&flags!=6&&flags!=4)||(align>1&&((align&(align-1))||((v^f)&(align-1)))))goto fail;
 unsigned first=(v-UBASE)>>12,last=(v-UBASE+mem-1)>>12;for(unsigned j=first;j<=last;j++)if(++total>64||!umap(p,j,flags==6?7:5))goto fail;
 for(unsigned j=0;j<sz;j++)*uptr(p,v+j,0)=b[f+j];if(flags==5&&entry>=v&&entry-v<sz)valid=1;
 }if(!valid)goto fail;
 /* Preserve legacy demo data address when not occupied. */
 if(!uptr(p,UBASE+4096,0)&&!umap(p,1,7))goto fail;
 for(unsigned j=1020;j<1024;j++)if(!umap(p,j,7))goto fail;
 p->entry=entry;p->sp=UBASE+0x400000;return 1;
 fail:ufree(p);return 0;
}
static void elf_test(void){
 static const uint8_t image[]={
127,69,76,70,1,1,1,0,0,0,0,0,0,0,0,0,2,0,3,0,1,0,0,0,0,0,0,64,52,0,0,0,0,0,0,0,0,0,0,0,52,0,32,0,1,0,0,0,0,0,0,0,1,0,0,0,84,0,0,0,0,0,0,64,0,0,0,64,12,0,0,0,12,0,0,0,5,0,0,0,1,0,0,0,187,21,0,0,0,184,2,0,0,0,205,128};
 struct uproc p={{0}};unsigned before=allocated_pages;unsigned ok=0;
 if(elf_load(image,sizeof image,&p)){if(urun(&p)==1)ok++;ufree(&p);}
 if(!elf_load(image,83,&p))ok++;
 uint8_t bad[sizeof image];for(unsigned i=0;i<sizeof image;i++)bad[i]=image[i];bad[76]=7;
 if(!elf_load(bad,sizeof bad,&p))ok++;
 print(ok==3&&before==allocated_pages?"PASS ELF32 LOAD REJECT CLEANUP\n":"FAIL ELF32 TEST\n");
}

static void extended_test(void){unsigned before=allocated_pages;struct uproc p={{0}};int ok=0;if(uinit(&p)){if(umap(&p,10,7)&&umap(&p,11,7)&&umap(&p,12,5)){uint8_t a[2]={42,43},b[2]={0,0};ok=ucopy(&p,UBASE+11*4096-1,a,2,1)&&ucopy(&p,UBASE+11*4096-1,b,2,0)&&b[0]==42&&b[1]==43&&!ucopy(&p,UBASE+12*4096-1,a,2,1)&&!ucopy(&p,0x200000,a,2,0)&&!ucopy(&p,UBASE+13*4096,a,2,0);}ufree(&p);}print(ok&&before==allocated_pages?"PASS CROSS PAGE BUFFER AND PERMISSIONS\n":"FAIL CROSS PAGE BUFFER AND PERMISSIONS\n");}
