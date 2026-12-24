#pragma once
/* V1 stored one zero-filled byte per pet. Bits 0..2 now mean owned,
 * bits 3..5 equipped. Keep the layout and pets1 key unchanged. */
_Static_assert(sizeof(pg_pet_t)==16 && sizeof(pg_save_t)==52,"pets1 layout");
typedef struct {
    const char *name,*effect;
    unsigned price;
    int food,joy,energy;
} pg_item_t;
static const pg_item_t pg_goods[]={
    {"红苹果","饱食 +22",3,22,0,0},
    {"胡萝卜","体力 +30",5,0,0,30},
    {"草莓蛋糕","心情 +25",10,0,25,0},
    {"贝雷帽","头饰",25,0,0,0},
    {"圆眼镜","眼饰",35,0,0,0},
    {"蝴蝶结","颈饰",50,0,0,0}
};
static const char *pg_stages[]={"幼年","成长","成熟","星耀"};
static const unsigned pg_steps[]={0,12,48,96};
static unsigned pg_stage(unsigned sessions){
    unsigned k=0;
    while(k<3 && sessions>=pg_steps[k+1])++k;
    return k;
}
static bool pg_owned(const pg_pet_t *p,int id){
    return id>=3 && id<6 && (p->gear & (1u<<(id-3)));
}
static bool pg_on(const pg_pet_t *p,int id){
    return pg_owned(p,id) && (p->gear & (1u<<id));
}
enum pg_result {PG_DONE,PG_FULL,PG_POOR,PG_BAD};
static enum pg_result pg_trade(pg_pet_t *p,int id){
    if(id<0||id>=6)return PG_BAD;
    const pg_item_t *item=&pg_goods[id];
    if(pg_owned(p,id)){
        p->gear^=1u<<id;
        return PG_DONE;
    }
    if(id<3 && (item->food?p->food:item->joy?p->joy:p->energy)>=100)return PG_FULL;
    if(p->coins<item->price)return PG_POOR;
    p->coins-=item->price;
    if(id>=3)p->gear|=(1u<<(id-3))|(1u<<id);
    p->food=pg_limit(p->food+item->food);
    p->joy=pg_limit(p->joy+item->joy);
    p->energy=pg_limit(p->energy+item->energy);
    return PG_DONE;
}
