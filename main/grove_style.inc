/* 48x48 transparent sprite shared by the room, carousel and study companion. */
/* Room and portrait are mutually exclusive on the LVGL thread. */
static void pg_patch(int x,int y,int w,int h,uint16_t c){
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)
        if((unsigned)i<48 && (unsigned)j<48)pg_small[j*48+i]=c;
}
static const uint16_t *pg_dress(int face,int gear){
    pg_pet_t *p=pg_current();
    unsigned stage=pg_stage(p->sessions);
    const uint16_t *src=pg_frames[grove.selected][face];
    const uint16_t ink=0x3905,gold=0xfe43,white=0xffde;
    memcpy(pg_small,src,48*48*sizeof(uint16_t));
    if(stage==0){
        memset(pg_small,0,48*48*sizeof(uint16_t));
        for(int y=0;y<42;y++)for(int x=0;x<42;x++)
            pg_small[(y+6)*48+x+3]=src[(y*48/42)*48+x*48/42];
    }else{
        /* Each species develops its own forehead markings and scarf. */
        const uint16_t colors[]={0x34d5,0xc25d,0x525f};
        uint16_t accent=colors[grove.selected];
        pg_patch(11,36,19,3,accent);pg_patch(12,39,4,5,accent);
        pg_patch(19,36,3,4,gold);
        if(stage>=2){
            for(int i=0;i<3;i++){
                int x=14+5*i,y=19+(i==1?2:0);
                pg_patch(x,y,3,2,white);pg_patch(x+1,y-1,1,4,white);
            }
            for(int i=0;i<2;i++){
                int x=i?36:0;
                pg_patch(x+1,30,5,8,ink);pg_patch(x+2,30,3,7,white);
                pg_patch(x,30,7,3,white);pg_patch(x+1,34,5,2,gold);
            }
        }
        if(stage==3){
            pg_patch(10,2,21,3,gold);pg_patch(10,6,21,2,gold);
            pg_patch(8,4,3,3,gold);pg_patch(30,4,3,3,gold);pg_patch(16,2,7,1,white);
        }
    }
    int y=stage?0:3;
    if(gear&8){
        pg_patch(7,10+y,25,8,ink);pg_patch(10,8+y,19,6,ink);pg_patch(21,6+y,4,3,ink);
        pg_patch(8,11+y,23,5,0xf285);pg_patch(11,9+y,17,6,0xf285);
        pg_patch(10,12+y,5,2,0xfe29);pg_patch(25,12+y,3,3,gold);
    }
    if(gear&16){
        int dy=stage?0:1;
        for(int i=0;i<2;i++){
            int x=(stage?6:7)+i*(stage?16:14),v=20+dy;
            pg_patch(x+2,v,9,2,ink);pg_patch(x+2,v+10,9,2,ink);
            pg_patch(x,v+2,2,8,ink);pg_patch(x+11,v+2,2,8,ink);
            pg_patch(x+2,v+2,2,2,white);
        }
        pg_patch(18,24+dy,5,2,ink);
    }
    if(gear&32){
        pg_patch(13,35+y/2,6,7,0xb8ca);pg_patch(22,35+y/2,6,7,0xb8ca);
        pg_patch(14,36+y/2,13,4,0xfb0c);pg_patch(19,36+y/2,3,4,gold);
    }
    return pg_small;
}
