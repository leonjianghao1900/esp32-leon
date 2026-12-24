#pragma once
/* One NVS blob keeps the wallet and its purchases in the same write. */
typedef struct {
    uint32_t time[4];
    uint8_t owned,placed,flower,claimed;
} pg_garden_t;
typedef struct {pg_save_t pets;pg_garden_t garden;} pg_world_t;
static pg_garden_t garden;
static const char *pg_flowers[]={"朝霞菊","星星葵","蓝铃花","音符兰"};
static const char *pg_decor[]={"海浪地毯","星星灯","粉色窗帘","云朵床"};
static const unsigned pg_price[]={15,20,25,30};
static const char *pg_titles[]={"初次发芽","练琴达人","花园大师","装修能手"};
static unsigned pg_growth(int i){
    return garden.time[i]>=3000?2:garden.time[i]>=1500;
}
static void pg_grow(unsigned i,uint32_t seconds){
    if(i>=4)return;
    uint32_t t=garden.time[i];
    garden.time[i]=UINT32_MAX-t<seconds?UINT32_MAX:t+seconds;
}
static unsigned pg_blooms(void){
    unsigned n=0;
    for(int i=0;i<4;i++)n+=pg_growth(i)==2;
    return n;
}
static bool pg_earned(int i){
    switch(i){
    case 0:for(int j=0;j<4;j++)if(pg_growth(j))return true;
        return false;
    case 1:return garden.time[3]>=3600;
    case 2:return pg_blooms()==4;
    default:return garden.owned==15;
    }
}
enum {PG_GARDEN,PG_DECOR,PG_ALBUM,PG_BADGE};
static const char *pg_apply(int tab,unsigned i,bool confirm){
    if(i>=4)return "无效选择";
    unsigned bit=1u<<i;
    pg_pet_t *p=pg_current();
    if(tab==PG_DECOR){
        if(!(garden.owned&bit)){
            if(p->coins<pg_price[i])return "金币不足";
            if(!confirm)return "再点一次购买";
            p->coins-=pg_price[i];garden.owned|=bit;
        }
        garden.placed^=bit;
    }else if(tab==PG_ALBUM){
        if(pg_growth(i)<2)return "开花后可摆放";
        garden.flower=garden.flower==i+1?0:i+1;
    }else if(tab==PG_BADGE){
        if(!pg_earned(i))return "尚未达成";
        if(garden.claimed&bit)return "已领取";
        garden.claimed|=bit;p->coins+=10;
    }else return "请从首页开始学习";
    return NULL;
}
