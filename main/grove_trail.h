#pragma once
typedef struct {
    uint32_t tickets,day,seconds;
    uint8_t tasks,paid,stamps,wood;
} pg_trail_t;
typedef struct {pg_world_t world;pg_trail_t trail;} pg_game_t;
static pg_trail_t trail={.tickets=1};
static bool pg_roll(uint32_t day){
    if(day<=trail.day)return false;
    trail.day=day;
    trail.tasks=trail.paid=0;trail.seconds=0;
    return true;
}
static bool pg_claim(unsigned i){
    if(i>=3 || !(trail.tasks&~trail.paid&(1u<<i)))return false;
    trail.paid|=1u<<i;
    if(i==0)trail.tickets++;
    else pg_current()->coins+=i==1?5:8;
    return true;
}
typedef struct {unsigned tier,coins;bool duplicate;} pg_loot_t;
/* Ticket, stamp, task and wallet are committed together at chest opening. */
static bool pg_loot(unsigned id,unsigned roll,pg_loot_t *out){
    if(id>=6||!trail.tickets||roll>=100)return false;
    unsigned tier=roll<10?2:(roll<35||trail.wood==2?1:0);
    bool duplicate=(trail.stamps&(1u<<id))!=0;
    unsigned coins=(5u<<tier)+(duplicate?3:0);
    trail.tickets--;
    trail.stamps|=1u<<id;
    trail.wood=tier?0:trail.wood+1;
    trail.tasks|=4;
    pg_current()->coins+=coins;
    *out=(pg_loot_t){tier,coins,duplicate};
    return true;
}
