/* Fixed-address flat applications; bounded synchronous execution. */
static unsigned exec_count17,exec_result17;
static int hex17(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
static unsigned launch17(const uint8_t *code,unsigned n){
 struct uproc p={{0}};if(!n||n>4096||!umake(&p,code,n)){print("EXEC LOAD FAILED\n");return 0;}
 unsigned r=urun(&p);ufree(&p);exec_count17++;exec_result17=r;return r;
}
static void exec17(const char *name){
 int idx=ram_index(name);if(idx<0){print("EXEC FILE NOT FOUND\n");return;}
 static uint8_t code[MC_DATA/2];unsigned n=0;const char *s=ramfiles[idx].data;
 while(*s){int a=hex17(*s++);if(!*s||n==sizeof code){print("INVALID EXEC HEX\n");return;}int b=hex17(*s++);if(a<0||b<0){print("INVALID EXEC HEX\n");return;}code[n++]=(a<<4)|b;}
 unsigned r=launch17(code,n);print("EXEC RESULT: ");print_num(r);print("\n");
}
static void apptest17(void){
 /* Calculate 7*3 in Ring 3, exit via scalar syscall. */
 static const uint8_t calc[]={0xbb,7,0,0,0,0x6b,0xdb,3,0xb8,2,0,0,0,0xcd,0x80};
 static const uint8_t query[]={0xb8,1,0,0,0,0xcd,0x80,0x89,0xc3,0xb8,2,0,0,0,0xcd,0x80};
 unsigned before=allocated_pages;unsigned a=launch17(calc,sizeof calc),b=launch17(query,sizeof query);
 print(a==1&&b==1&&allocated_pages==before?"PASS USER APPLICATIONS AND CLEANUP\n":"FAIL USER APPLICATIONS OR CLEANUP\n");
}
static void execstat17(void){print("EXEC RUNS: ");print_num(exec_count17);print(" LAST RESULT: ");print_num(exec_result17);print("\n");}
