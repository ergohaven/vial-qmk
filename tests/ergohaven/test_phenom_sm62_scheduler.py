#!/usr/bin/env python3
"""Actual LCD caller + LVGL compositor. Byte budgets are native, not MCU timing."""
import os, sys
import test_phenom_sm62 as prod
from test_phenom_home_raster import C as boundary
preamble = boundary[:boundary.index('static void draw(')]
preamble = preamble.replace('static uint8_t cmd,bl;', 'static unsigned transfers,bytes,pixel_bytes,strips;static uint8_t cmd,bl;static unsigned col;')
preamble = preamble.replace('if(!data)cmd=*b;', 'transfers++;bytes+=n;if(data && cmd==0x2c)pixel_bytes+=n;if(!data)cmd=*b;')
preamble = preamble.replace('else if(cmd==0x2b)', 'else if(cmd==0x2a){col=((unsigned)b[0]<<8|b[1]);assert(col<240);}\n else if(cmd==0x2b)')
preamble = preamble.replace('assert(n==480);memcpy(raster[row],b,n);', 'assert(n<=480 && col*2+n<=480);memcpy(raster[row]+col*2,b,n);')
preamble = preamble.replace('raster[280][480],before[280][480]', 'raster[280][560],before[280][560]')
preamble = preamble.replace('static unsigned col;', 'static unsigned col;static bool landscape;')
preamble = preamble.replace('assert(col<240)', 'col-=landscape?20:0;assert(col<(landscape?280:240))')
preamble = preamble.replace(')-20;assert(row<280)', ')-(landscape?0:20);assert(row<(landscape?240:280))')
preamble = preamble.replace('assert(n<=480 && col*2+n<=480)', 'assert(n<=560 && col*2+n<=560)')
preamble = preamble.replace('else if(cmd==0x2a)', 'else if(cmd==0x36){landscape=(*b & 0x20)!=0;}\n else if(cmd==0x2a)')
prod.C = preamble + prod.STRIP + r'''
static unsigned t,iterations,max_bytes,rotation;
static void tick(unsigned layer,const char *name){
 unsigned tx=transfers,b=bytes,windows=strips;iterations++;
 // Cooperative input service: this stands for the next keyboard scan/event/LED iteration.
 unsigned now=t++;
 phenom_lcd_task(now,50,1,rotation,layer,name,true,true,now);
 unsigned cost=bytes-b;if(cost>max_bytes)max_bytes=cost;
 unsigned budget=(rotation&1)?1131:971;
 if(cost>budget)fprintf(stderr,"unbounded iteration: %u bytes, %u SPI calls\n",cost,transfers-tx);
 assert(cost<=budget && "one loop must transfer at most two full-width rows' worth of pixels plus one window");
 assert(strips-windows<=1);
}
static bool same_scene(void){for(unsigned y=0;y<280;y++)if(memcmp(before[y],raster[y],480))return false;return true;}
static void settle(unsigned layer,const char *name){for(unsigned i=0;i<800;i++)tick(layer,name);}
int main(int argc,char **argv){(void)argc;(void)argv;
 status(0,false,0,0,false,true);phenom_lcd_select(true,0);
 t=0;tick(0,"MAIN");t=10;tick(0,"MAIN");t=130;tick(0,"MAIN");t=250;tick(0,"MAIN");
 assert(!bl && "conceal incomplete cold frame");
 // Release arrives while the boot frame is pending; keyboard/LED service advances next iteration.
 unsigned release_iteration=iterations+1;bool key_down=true,layer_led=true;
 key_down=false;layer_led=key_down;tick(1,"PRESSED");
 assert(!layer_led && iterations==release_iteration && !bl);
 tick(0,"MAIN");settle(0,"MAIN");assert(bl==50);
 memcpy(before,raster,sizeof(raster));unsigned idle=transfers;
 settle(0,"MAIN");assert(transfers==idle);
 // Preserve golden scene, and limit real layer updates to the header/name dirty bands.
 unsigned pixels=pixel_bytes;tick(1,"PRESSED");assert(bl==50);
 for(unsigned i=0;i<3;i++){tick(1,"PRESSED");assert(bl==50);}
 tick(0,"MAIN");settle(0,"MAIN");assert(same_scene());
 assert(pixel_bytes-pixels<240*100*2*2 && "layer changes must not redraw stars/product/status/full root");
 // Modifier release and a name replacement during an in-flight scene must converge to the latest state.
 status(1,true,0xff,7,true,true);tick(2,"Разработка");
 status(0,false,0,0,false,true);tick(0,"MAIN");settle(0,"MAIN");assert(same_scene());
 // Inactivity and wake do not create redraws or change logical brightness.
 unsigned tx=transfers;t+=60001;phenom_lcd_task(t,50,1,0,0,"MAIN",true,true,t-60001);assert(!bl);
 tick(0,"MAIN");assert(bl==50 && tx==transfers);
 // Ownership reacquisition must completely repaint hidden panel RAM even with the same view.
 phenom_lcd_select(false,t);memset(raster,0,sizeof(raster));phenom_lcd_select(true,t);
 tick(0,"MAIN");t+=10;tick(0,"MAIN");t+=120;tick(0,"MAIN");t+=120;tick(0,"MAIN");assert(!bl);
 settle(0,"MAIN");assert(bl==50 && same_scene());
 fail=true;status(1,false,0,0,false,true);tick(0,"MAIN");assert(!bl);
 fail=false;tick(0,"MAIN");t+=10;tick(0,"MAIN");t+=120;tick(0,"MAIN");t+=120;tick(0,"MAIN");settle(0,"MAIN");assert(bl==50);
 // Cancel in-flight old geometry before applying a different orientation.
 rotation=1;tick(0,"MAIN");assert(!bl);tick(0,"MAIN");assert(!bl);
 rotation=3;tick(0,"MAIN");assert(!bl);settle(0,"MAIN");assert(bl==50);
 unsigned tx3=transfers;settle(0,"MAIN");assert(tx3==transfers);
 status(0,false,0,0,false,true);rotation=2;settle(0,"MAIN");assert(bl==50 && same_scene());
 rotation=0;settle(0,"MAIN");assert(bl==50 && same_scene());
 printf("PASS actual cooperative caller: max %u bytes/iteration, %u input opportunities; boot concealment, latest release, partial dirty scene, idle, timeout/wake, reacquire, TX recovery (native, no physical timing)\n",max_bytes,iterations);
}
'''
if __name__=='__main__':sys.exit(prod.main())
