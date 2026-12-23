// SKY CLASH - a one or two player fighting game with polygon fighters. Simulation at 60 Hz.
//
// A larger example: it brings its own perspective, polygon filler and font, and uses the SDK
// for video, input and sound. SELECT switches between GR.10 and mode E: the picture is drawn
// once with 9 colors and gfx_remap() reduces it to the 4 of mode E.
#include <stdlib.h>
#include <string.h>
#include "accel.h"
#include "accel_gfx.h"
#include "accel_pad.h"
#include "accel_snd.h"
#define H GFX_H
#define W GFX_W
#define pix (&gfx_pixels[0][0])
enum { TITLE, READY, LIVE, RESULT, FINISH };
enum { IDLE, PUNCH, KICK, LOW, BLOCK, HURT, FALL };
typedef struct { int x,hp,wins,move,t,walk,jump; } Player;
static Player f[2];
static int phase,age,timer,mode,versus,buttons,impact,winner,ring,freeze,roundNo,clock60;
static float elapsed;
static int min(int a,int b){return a<b?a:b;}
static int max(int a,int b){return a>b?a:b;}
static int clamp(int a,int l,int h){return max(l,min(h,a));}
static void round_start(void){
    for(int i=0;i<2;i++) f[i]=(Player){.x=i?68:-68,.hp=100,.wins=f[i].wins};
    timer=1800; age=impact=freeze=ring=0; phase=READY; winner=-1;
    roundNo++;
}
static void start(void){
    f[0].wins=f[1].wins=roundNo=0;
    round_start();
}
static void set_video(void){
    // sky, ink, white, red, blue, skin, gold, stone, shade
    static const uint8_t gr10[]={0x94,0x00,0x0e,0x46,0x92,0x2c,0x1e,0x0a,0x06};
    static const uint8_t mode_e[]={0x94,0x00,0x0e,0x46};
    static const uint8_t to_mode_e[16]={0,1,2,3,1,2,2,0,1};
    static const uint8_t rows[]={70,82,92,100,106,111,124};
    static const uint8_t sky[]={0x96,0x98,0x9a,0x9c,0x9e,0x2e,0x08};
    gfx_mode(mode?GFX_GR10:GFX_MODE_E);
    if(mode)gfx_palette(gr10,9);
    else{gfx_palette(mode_e,4);gfx_remap(to_mode_e);}
    gfx_pair(GFX_PAIR_LEFT);
    for(int i=0;i<7;i++)gfx_split(rows[i],0,sky[i]);
}
static void init(void){
    mode=versus=buttons=clock60=0; elapsed=0; start(); phase=TITLE;
    set_video(); snd_stop();
}
static int height(Player p){return p.jump*(36-p.jump)/7;}
static void act(Player *p,int m,int t){p->move=m;p->t=t;}
static int cpu(int gap){
    int n=timer%78;
    if(gap>105)return 4;
    if(n<13)return 8;
    if(n<24)return 2;
    if(n==36||n==65)return 16|(gap>78?4:(timer/78)%3==1?2:0);
    return gap>68?4:0;
}
static void control(int i,int j,int fire){
    Player *p=f+i;
    if(p->jump)p->jump--;
    if(p->t && --p->t)return;
    act(p,IDLE,0);
    if((j&1)&&!p->jump)p->jump=35;
    if(fire){
        if(j&2)act(p,LOW,29);
        else if((j&(i?4:8))||p->jump)act(p,KICK,32);
        else act(p,PUNCH,19);
    }else if((j&2)&&!p->jump)act(p,BLOCK,0);
    else{
        int d=!!(j&8)-!!(j&4);
        p->x=clamp(p->x+2*d,-218,218);
        if(d)p->walk=(p->walk+1)%24;
        else p->walk=0;
    }
}
static int contact(int i,int gap){
    Player a=f[i],b=f[1-i];
    if(b.move==FALL || abs(height(a)-height(b))>32)return 0;
    if(a.move==PUNCH&&a.t==12&&gap<=79)return 11;
    if(a.move==KICK&&a.t==19&&gap<=105)return 18;
    if(a.move==LOW&&a.t==17&&gap<=93&&!b.jump)return 14;
    return 0;
}
enum { FIRE2=256 };                       // second player's trigger, just pressed
static void tick(int j,int k,int pressed){
    clock60=(clock60+1)%3600; age++;
    if(impact)impact--;
    if(phase==TITLE||phase==FINISH){
        if(pressed&PAD_OPTION)versus^=1;
        if(pressed&(PAD_START|PAD_FIRE))start();
        return;
    }
    if(phase==READY){if(age>=78){phase=LIVE;age=0;}return;}
    if(phase==RESULT){
        if(age>120){
            if(f[0].wins==2||f[1].wins==2){phase=FINISH;age=0;}
            else round_start();
        }
        return;
    }
    if(freeze){freeze--;return;}
    if(!versus)k=cpu(f[1].x-f[0].x);
    control(0,j,pressed&16);
    control(1,k,versus?(pressed&FIRE2):(k&16));
    int gap=f[1].x-f[0].x;
    if(gap<54){f[0].x=clamp((f[0].x+f[1].x)/2-27,-218,164);f[1].x=f[0].x+54;gap=54;}
    int damage[2]={contact(1,gap),contact(0,gap)};
    for(int i=0;i<2;i++)if(damage[i]){
        Player *p=f+i;
        impact=8; freeze=3;
        if(p->move==BLOCK&&damage[i]!=14)continue;
        p->hp=max(0,p->hp-damage[i]);
        p->x+=(i?1:-1)*(damage[i]==11?11:26);
        p->jump=0;
        if(abs(p->x)>224){ring=1;p->hp=0;}
        if(!p->hp||damage[i]==14||damage[i]==18)act(p,FALL,44);
        else act(p,HURT,15);
    }
    timer--;
    if(!timer||!f[0].hp||!f[1].hp){
        phase=RESULT;age=0;
        winner=f[0].hp==f[1].hp?-1:f[0].hp>f[1].hp?0:1;
        if(winner>=0)f[winner].wins++;
    }
}
static void update(const AccelInput *in,float dt){
    pad_update(in);
    int j=pad_held(0)&31,k=pad_held(1)&31;
    buttons|=pad_pressed(0)|(pad_pressed(1)&PAD_FIRE?FIRE2:0);
    if(buttons&PAD_SELECT){mode^=1;buttons&=~PAD_SELECT;set_video();}
    for(int n=pad_ticks(&elapsed,dt);n>0;n--){tick(j,k,buttons);buttons=0;}
}

// World coordinates: y up, positive z away from camera.
typedef struct {int x,y,z;} V;
typedef struct {int x,y;} P;
static int center,dist,yaw;
static P project(V p){
    int u=p.x-center, z=dist+p.z+u*yaw/256;
    z=max(60,z);
    return (P){80+(u-p.z*yaw/256)*190/z,107+(50-p.y)*325/z};
}
enum { SKY,INK,WHITE,RED,BLUE,SKIN,GOLD,STONE,SHADE };
static void rect(int x,int y,int r,int b,int c){gfx_rect(x,y,r-x,b-y,c);}
static int left[H],right[H];
static void quad(P a,P b,P c,P d,int col){
    P v[]={a,b,c,d,a};
    int lo=H,hi=0;
    for(int i=0;i<4;i++){
        P s=v[i],e=v[i+1];
        if(s.y==e.y)continue;
        int up=s.y>e.y;
        if(up){P tmp=s;s=e;e=tmp;}
        int start=max(0,s.y),end=min(H,e.y);
        if(start>=end)continue;
        lo=min(lo,start);hi=max(hi,end);
        int dx=(e.x-s.x)*256/(e.y-s.y),x=s.x*256+(start-s.y)*dx;
        int *edge=up?left:right;
        for(int y=start;y<end;y++,x+=dx)edge[y]=(x+128)>>8;
    }
    for(int y=lo;y<hi;y++){
        int l=max(0,min(left[y],right[y])),r=min(W,max(left[y],right[y]));
        if(l<r)memset(pix+W*y+l,col,r-l);
    }
}
static void floor_tile(int x,int z,int w,int h,int color){
    quad(project((V){x,0,z}),project((V){x+w,0,z}),
         project((V){x+w,0,z+h}),project((V){x,0,z+h}),color);
}
// Cumulus clouds: rows of half circles.
#include <math.h>
static const int circ[33]={256,256,255,255,254,253,251,250,248,246,243,240,237,234,230,226,222,217,212,206,200,193,186,178,169,160,149,137,124,108,89,63,0};
static void draw_cloud(int32_t cxs_q, int32_t base_q, int32_t w_q, int puffs, int top_limit) {
    int32_t aspect_q8 = 150;
    int base = (int)(base_q >> 8);
    int sh_y = (int)((base_q - 640) >> 8);                // base - 2.5 rows: shadow below
    int y1 = base < top_limit ? base : top_limit - 1;
    for (int p = 0; p < puffs; p++) {
        float u = puffs > 1 ? (float)p / (puffs - 1) : 0.5f;
        int32_t px_q = cxs_q + (int32_t)((u - 0.5f) * 1.3f * w_q);
        int32_t r_q = (int32_t)(w_q * (0.32f + 0.18f * sinf(u * 3.14159265f)));
        if (r_q < 256) continue;
        int y0 = (int)((base_q - r_q) >> 8);
        if (y0 < 0) y0 = 0;
        for (int y = y0; y <= y1; y++) {
            int32_t dy_q = base_q - (y << 8);
            int ti = dy_q <= 0 ? 0 : (int)((dy_q * 32) / r_q);
            if (ti > 32) ti = 32;
            int32_t hw_q = (((r_q * circ[ti]) >> 8) * aspect_q8) >> 8;
            int x0 = (int)((px_q - hw_q) >> 8), x1 = (int)((px_q + hw_q) >> 8);
            if (x0 < 0) x0 = 0;
            if (x1 > W - 1) x1 = W - 1;
            if (x0 > x1) continue;
            memset(pix+y*W+x0, y > sh_y ? SKY : WHITE, x1 - x0 + 1);
        }
    }
}
static void stage(void){
    gfx_clear(SKY);
    static const int clouds[][4]={{18,97,24,4},{40,105,14,3},{76,102,32,5},{115,105,14,3},{145,95,26,4},{184,103,22,4}};
    for(int i=0;i<6;i++){
        const int *c=clouds[i];
        int x=(c[0]+clock60/18-center/5+228)%200-28;
        draw_cloud(x*256,c[1]*256,c[2]*256,c[3],108);
    }
    rect(0,111,W,H,SKY);
    floor_tile(-224,-136,448,360,SHADE);
    for(int z=224;z>=-91;z-=45)
        for(int x=-224;x<224;x+=56)
            floor_tile(x+1,z-43,54,42,STONE);
    for(int i=0;i<2;i++){
        int x=f[i].x;
        for(int z=-9;z<=9;z++){
            int w=37-z*z/3;
            P a=project((V){x-w,0,z}),b=project((V){x+w,0,z});
            rect(a.x,a.y,b.x,a.y+1,INK);
        }
    }
}
static int origin,sign,fall,lift;
static P joint(int x,int y,int z){
    int co=256-fall*fall/256,si=fall*(512-fall)/256;
    // Rotate around the hip so both legs stay above the platform.
    int X=(x*co-(y-32)*si)/256,Y=(x*si+y*co)/256;
    if(fall)Y=max(Y,6*fall/256);
    return project((V){origin+sign*X,max(0,Y)+lift+fall/30,z});
}
// Tapered limbs, three visible facets with a ridge facing the camera.
static void limb(V a,V b,int r,int s,int light,int dark){
    int dx=b.x-a.x,dy=b.y-a.y;
    int len=max(1,max(abs(dx),abs(dy))+min(abs(dx),abs(dy))*3/8);
    P v[2][4];
    for(int i=0;i<2;i++){
        V p=i?b:a;int w=i?s:r;
        for(int j=0;j<4;j++){
            int u=j==0?-w:j==1?-w/2:j==2?w/3:w;
            v[i][j]=joint(p.x+dy*u/len,p.y-dx*u/len,p.z-(j==1||j==2?w:0));
        }
    }
    for(int j=0;j<3;j++)quad(v[0][j],v[0][j+1],v[1][j+1],v[1][j],j==0?dark:light);
}
#define B(x,y,z) ((V){x,y,z})
static void model(int i){
    Player p=f[i];
    origin=p.x; sign=i?-1:1;lift=height(p);
    int t=p.t,m=p.move;
    fall=m==FALL?(phase==RESULT?min(256,age*16):min(256,min(44-t,t)*19)):0;
    int step=p.walk?abs(p.walk-12)-6:0;
    if(m==FALL){
        int n=phase==RESULT?min(age,24):44-t;
        lift=ring?-(n*n/4):max(0,n*(20-n)/5);
    }
    int kick=m==KICK||m==LOW?clamp(16-abs(t-(m==LOW?17:19))*2,0,16):0;
    int punch=m==PUNCH?clamp(16-abs(t-12)*3,0,16):0;
    int crouch=m==BLOCK?15:m==LOW?11:0;
    int h=48-crouch+(clock60/14+i)%2, lean=6+punch/2-kick-(m==HURT?t*2:0);
    int suit=i?RED:BLUE,trim=i?GOLD:WHITE;
    for(int k=0;k<2;k++){
        int d=k?1:-1,z=-d*8;
        int foot=d*(25+step),fy=5+max(0,d*step);
        int knee=d*15+9,ky=27-crouch/2;
        if(k){
            foot+=kick*4;fy+=kick*(m==LOW?1:4);
            knee+=kick;ky+=kick*(m==LOW?0:2);
        }
        limb(B(d*4,h,z),B(knee,ky,z),11,8,suit,INK);
        limb(B(knee,ky+2,z),B(foot,fy,z),9,5,suit,INK);
        limb(B(foot-4,fy,z),B(foot+10,fy-1,z),5,4,trim,INK);
    }
    int sy=h+31,head=lean+4;
    for(int k=0;k<2;k++){
        if(k){
            limb(B(0,h-4,0),B(lean,sy,0),10,i?15:13,i?SKIN:suit,i?RED:INK);
            limb(B(0,h-1,0),B(1,h+5,0),12,11,INK,INK);
            limb(B(head,sy-1,0),B(head,sy+17,0),7,10,SKIN,SHADE);
            limb(B(head-2,sy+12,0),B(head-4,sy+20+i*3,0),11,7,INK,INK);
            limb(B(head,sy+10,0),B(head,sy+13,0),10,10,trim,trim);
            limb(B(head+6,sy+6,-5),B(head+9,sy+6,-5),2,2,INK,INK);
            if(i)limb(B(head-6,sy+16,0),B(head-11,sy+26,0),6,2,INK,INK);
            else limb(B(head-8,sy+11,0),B(head-23,sy+5+clock60/8%3,0),2,1,WHITE,WHITE);
        }
        int z=k?-13:12,ex=lean+(k?-4:16),ey=sy-17;
        int fx=lean+(k?18:33),fy=sy+(k?6:5);
        if(m==BLOCK){fx=lean+16+k*5;fy=sy+12;ex=lean+13;}
        if(k){ex+=punch*2;ey+=punch;fx+=punch*5/2;fy+=punch/3;}
        if(m==HURT||fall){fx-=26;fy-=28;}
        if(phase==FINISH&&winner==i){ey=sy+15;fy=sy+34;}
        limb(B(lean,sy-2,z),B(ex,ey,z),8,6,SKIN,SHADE);
        limb(B(ex,ey,z),B(fx,fy,z),6,4,SKIN,SHADE);
        limb(B(fx-2,fy-4,z),B(fx+2,fy+5,z),6,5,i?BLUE:RED,INK);
    }
}

static void label(int x,int y,const char *str,int scale,int color){
    static const unsigned short font[]={
        075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
        025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,
        055655,044447,057755,057775,025552,065644,025573,065655,034217,072222,
        055557,055552,055775,055255,055222,071247};
    x-=strlen(str)*2*scale;
    for(;*str;str++,x+=4*scale){
        if(*str==' ')continue;
        int bits=font[*str>='A'?*str-'A'+10:*str-'0'];
        for(int b=0;b<15;b++)if(bits&(1<<(14-b))){
            int u=x+b%3*scale,v=y+b/3*scale*2;
            rect(u,v,u+scale,v+2*scale,color);
        }
    }
}
static void banner(int y,const char *s,int size){
    label(82,y+3,s,size,INK);label(80,y,s,size,GOLD);
}
static void hud(void){
    if(phase==TITLE){
        banner(8,"SKY CLASH",4);
        rect(40,46,120,72,INK);banner(49,versus?"2 PLAYERS":"1 PLAYER",2);
        rect(50,154,110,182,INK);banner(158,"START",2);return;
    }
    for(int i=0;i<2;i++){
        int x=i?94:2,w=f[i].hp*60/100;
        rect(x,6,x+64,18,INK);rect(x+2,8,x+62,16,RED);
        rect(i?x+62-w:x+2,8,i?x+62:x+2+w,16,WHITE);
        label(i?142:18,21,i?"ROK":"KAI",2,GOLD);
        for(int n=0;n<2;n++){
            int u=i?96+n*10:56-n*10;
            rect(u,22,u+8,31,INK);
            if(n<f[i].wins)rect(u+2,24,u+6,29,GOLD);
        }
    }
    int sec=(timer+59)/60;
    char num[]={'0'+sec/10,'0'+sec%10,0};
    label(80,6,num,2,GOLD);
    if(phase==READY){
        char msg[]="SET 0";msg[4]+=min(roundNo,9);
        banner(34,age<40?msg:"READY",3);
    }
    if(phase==RESULT)banner(43,winner<0?"DRAW":ring?"RING OUT":!timer?"TIME":"KO",4);
    if(phase==FINISH){
        rect(50,154,110,182,INK);banner(38,winner?"ROK WINS":"KAI WINS",3);banner(158,"START",2);
    }
}
static void render(uint8_t *win){
    center=(f[0].x+f[1].x)/2;
    dist=max(265,150+(f[1].x-f[0].x)*3/2);
    yaw=phase==RESULT?min(70,age):phase==TITLE?abs(clock60%240-120)-60:14;
    if(phase==RESULT||phase==FINISH){
        int n=phase==FINISH?60:min(60,age);
        dist+=n;
        if(winner>=0)center+=(f[1-winner].x-center)*n/180;
    }
    stage();model(1);model(0);hud();
    gfx_present(win);
    snd_stop();
    if(phase==LIVE){
        for(int i=0;i<2;i++)if(f[i].move>=PUNCH&&f[i].move<=LOW&&f[i].t>14){
            snd_set(3,f[i].t*2,0x82);
        }
    }
    if(impact){snd_set(0,90-impact*9,0x80+impact);}
    if(phase==TITLE||phase==FINISH||phase==READY){
        static const int notes[]={60,80,48,40,60,53,45,36};
        snd_set(1,notes[(clock60/12)%8],0xa0+max(0,5-clock60%12));
        snd_set(2,clock60%96<48?121:161,0xa3);
    }
    if(phase==RESULT&&age<40){snd_set(0,40+age*4,0xa6);}
    snd_present(win);
}
const AccelGame accel_game={"Sky Clash",init,update,render};
