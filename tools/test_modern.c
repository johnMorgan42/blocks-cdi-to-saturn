/* Checks for the modern rules, run on this computer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/modern.h"
static int clears; static unsigned last_rows; static int levels;
void on_modern_clear(modern_t*g,unsigned r){(void)g;clears++;last_rows=r;} void on_modern_level(modern_t*g){(void)g;levels++;} void on_modern_land(modern_t*g){(void)g;}
static int fails; static void ok(int c,const char*n){printf("%s %s\n",c?"ok  ":"FAIL",n);if(!c)fails++;}
static modern_t g;
static void fresh(int type){modern_start(&g,5,0,0);memset(g.board,0,sizeof g.board);g.type=type;g.rot=0;g.x=3;g.y=HIDDEN-1;g.score=0;g.combo=-1;}
static void rows(const char**s,int n){for(int r=0;r<n;r++)for(int c=0;c<10;c++)g.board[ROWS-n+r][c]=s[r][c]=='#';}
static void idle(int n){while(n--)modern_step(&g,0,0,0,0,0,0,0);}
int main(void){int i,j,k;
 {int bad=0;for(int s=1;s<200;s++){modern_start(&g,s,0,0);int seq[14],n=0;seq[n++]=g.type;for(i=0;i<3;i++)seq[n++]=g.next[i];
   while(n<14){g.over=0;memset(g.board,0,sizeof g.board);modern_step(&g,0,0,0,0,0,0,1);seq[n++]=g.next[2];}
   for(j=0;j<2;j++){int m=0;for(k=0;k<7;k++)m|=1<<seq[j*7+k];if(m!=127)bad++;}}ok(!bad,"every run of 7 pieces has each shape once");}
 fresh(4);modern_step(&g,0,0,0,0,0,0,1);ok(g.score==2*(ROWS-2-(HIDDEN-1)),"hard drop gives 2 a row");
 fresh(4);i=g.y;for(j=0;j<200&&g.y<ROWS-2;j++)modern_step(&g,0,0,1,0,0,0,0);ok(g.score==ROWS-2-i,"soft drop gives 1 a row");
 fresh(4);g.y=ROWS-2;idle(LOCK_T);ok(g.type==4&&g.board[ROWS-1][4]==0,"piece waits before locking");idle(2);ok(g.board[ROWS-1][4]==5,"then locks after half a second");
 fresh(4);j=g.next[0];modern_step(&g,0,0,0,0,0,1,0);ok(g.hold==4&&g.type==j,"hold stores the piece");k=g.type;modern_step(&g,0,0,0,0,0,1,0);ok(g.type==k,"hold works once a piece");
 modern_step(&g,0,0,0,0,0,0,1);k=g.type;modern_step(&g,0,0,0,0,0,1,0);ok(g.type==4&&g.hold==k,"hold swaps back");
 {const char*s[]={"###.######","###.######","###.######","###.######"};fresh(1);rows(s,4);g.rot=1;g.x=1;g.y=ROWS-8;modern_step(&g,0,0,0,0,0,0,1);ok(g.lines==4&&g.score==800+2*4,"tetris scores 800");
  rows(s,4);g.type=1;g.rot=1;g.x=1;g.y=ROWS-4;g.score=0;g.over=0;modern_step(&g,0,0,0,0,0,0,1);ok(g.score==1250&&g.last_b2b,"second tetris in a row scores 1200 plus 50 combo");}
 {const char*s[]={"...##.....","...#......","####.#####"};/* T-spin double needs an overhang */
  const char*t[]={"....##....","###...####","####.#####"};(void)s;fresh(4);rows(t,3);g.rot=1;g.x=3;g.y=ROWS-3;
  /* T pointing right at the slot, turn clockwise to point down */
  modern_step(&g,0,0,0,1,0,0,0);ok(g.rot==2&&g.x==3&&g.y==ROWS-3,"T turns into the slot");modern_step(&g,0,0,0,0,0,0,1);
  ok(g.last_spin==2&&g.lines==2&&g.score==1200,"T-spin double scores 1200");}
 {const char*t[]={"....##....","###...####","####.#####"};fresh(4);rows(t,3);g.rot=2;g.x=3;g.y=ROWS-3;g.spun=0;modern_step(&g,0,0,0,0,0,0,1);ok(g.last_spin==0&&g.score==300,"same landing without a turn is a plain double");}
 /* T-spin triple: needs the last kick */
 {const char*t[]={"...#......","..........","###.######","###..#####","###.######"};fresh(4);rows(t,5);g.x=3;g.y=ROWS-5;modern_step(&g,0,0,0,1,0,0,0);ok(g.rot==1&&g.x==2&&g.y==ROWS-3&&g.kick==4,"T kicks down into the triple slot");modern_step(&g,0,0,0,0,0,0,1);ok(g.last_spin==2&&g.lines==3&&g.score==1600,"T-spin triple scores 1600");}
 fresh(4);g.x=-0;g.rot=1;g.x=-1;g.y=10;modern_step(&g,0,0,0,1,0,0,0);ok(g.rot==2&&g.x==0,"kicks off the left wall");
 fresh(1);g.rot=1;g.x=-2;g.y=10;modern_step(&g,0,0,0,1,0,0,0);ok(g.rot==2&&g.x>=0,"I piece kicks off the left wall");
 fresh(4);modern_step(&g,1,0,0,0,0,0,0);ok(g.x==2,"tap moves one");for(i=0;i<9;i++)modern_step(&g,1,0,0,0,0,0,0);ok(g.x==2,"waits before repeating");for(i=0;i<8;i++)modern_step(&g,1,0,0,0,0,0,0);ok(g.x==0,"then slides to the wall");
 fresh(4);idle(119);i=g.y;ok(i==HIDDEN-1+1||i==HIDDEN-1+2,"level 1 falls about one row a second");
 {static const int want[9]={20,25,30,35,40,45,50,55,60};int bad=0,n=0;fresh(1);levels=0;
  for(k=0;k<9;k++){int c=0;while(g.level==k&&c<200){memset(g.board,0,sizeof g.board);for(j=0;j<10;j++)if(j!=3)g.board[ROWS-1][j]=1;g.type=1;g.rot=1;g.x=1;g.y=ROWS-4;g.over=0;modern_step(&g,0,0,0,0,0,0,1);c++;n++;}if(c!=want[k])bad++;}
  ok(!bad&&g.level==9&&n==360&&levels==9,"level goals are 20,25..60 lines, 360 to the last level");
  for(k=0;k<100;k++){memset(g.board,0,sizeof g.board);for(j=0;j<10;j++)if(j!=3)g.board[ROWS-1][j]=1;g.type=1;g.rot=1;g.x=1;g.y=ROWS-4;g.over=0;modern_step(&g,0,0,0,0,0,0,1);}ok(g.level==9,"last level goes on");}
 {int f[10];for(k=0;k<10;k++){modern_start(&g,5,k,0);g.y=HIDDEN;g.gravity=0;i=0;while(g.y<HIDDEN+15&&i<2000){modern_step(&g,0,0,0,0,0,0,0);i++;}f[k]=i;}printf("60ths to fall 15 rows, by level:");for(k=0;k<10;k++)printf(" %d",f[k]);puts("");j=1;for(k=1;k<10;k++)j&=f[k]<f[k-1];ok(j,"every level is faster than the last");}
 {int bad=0,lines=0;fresh(1);g.endless=1;levels=0;for(k=0;k<1500;k++){memset(g.board,0,sizeof g.board);for(j=0;j<10;j++)if(j!=3)g.board[ROWS-1][j]=1;g.type=1;g.rot=1;g.x=1;g.y=ROWS-4;g.over=0;modern_step(&g,0,0,0,0,0,0,1);lines++;
   if(g.level!=levels||(lines==359&&levels!=8)||(lines==360&&levels!=9)||(lines==419&&levels!=9)||(lines==420&&levels!=10)||(lines==720&&levels!=15))bad++;}
  ok(!bad&&levels==9+19,"marathon: same goals to level 10, then a level every 60 lines for ever");}
 {int f[18];for(k=0;k<18;k++)for(int dn=0;dn<2;dn++){modern_start(&g,5,0,0);g.endless=1;g.level=k;g.type=0;g.y=HIDDEN;g.gravity=0;i=0;while(g.y<HIDDEN+15&&i<2000){modern_step(&g,0,0,dn,0,0,0,0);i++;}if(!dn)f[k]=i;else if(i>f[k])f[k]=-1;}
  printf("marathon, 60ths to fall 15 rows:");for(k=0;k<18;k++)printf(" %d",f[k]);puts("");j=1;for(k=1;k<18;k++)j&=f[k]<=f[k-1]&&f[k]>0;ok(j&&f[17]==1,"marathon never slows, Down never slows a piece, and it tops out at instant");}
 /* random play: nothing ever goes out of bounds or overlaps */
 {long n=0,L=0;int bad=0;srand(3);for(k=0;k<3000;k++){modern_start(&g,k+1,k%10,(k%4)*4);if(k&1){g.endless=1;g.level=k%20;}int d=0;for(j=0;j<4000&&!g.over;j++){if(rand()%8==0)d=rand()%3-1;
   modern_step(&g,d<0,d>0,rand()%4==0,rand()%12==0,rand()%14==0,rand()%60==0,rand()%40==0);n++;
   if(!g.over)for(int r=0;r<4;r++)for(int c=0;c<4;c++)if(modern_cell(g.type,g.rot,r,c)){int x=g.x+c,y=g.y+r;if(x<0||x>9||y<0||y>=ROWS||g.board[y][x])bad++;}}
   L+=g.lines;}printf("random play: %ld steps, %ld lines, %d level-ups\n",n,L,levels);ok(!bad,"piece never overlaps or leaves the well");}
 printf(fails?"%d FAILED\n":"ALL PASS\n",fails);return !!fails;}
