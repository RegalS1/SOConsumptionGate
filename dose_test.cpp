#include "Doses.h"
#include <cassert>
#include <cstdio>
int main(){
    so::LiveDoses live;
    so::DoseGate gate;
    int calls=0;
    auto use=[&]{++calls;return true;};
    int a,b;
    assert(gate.check(live,1,false,10,true,use) && !calls);
    assert(gate.check(live,1,false,10,false,use));
    assert(!gate.check(live,2,false,11,false,use));
    live.add(1,&a);live.add(1,&b);
    assert(!gate.check(live,1,false,20,false,use));
    assert(gate.check(live,2,false,20,false,use));
    live.add(2,&b);
    assert(!gate.check(live,3,true,22,false,use) && calls==2);
    gate.reset();
    live={}; live.add(1,&a);
    assert(gate.check(live,1,true,50,false,use));
    live.add(1,&a);
    assert(!gate.check(live,1,true,60,false,use));
    assert(!gate.check(live,2,false,2000,false,use));
    live={};
    assert(!gate.check(live,3,false,3000,false,[]{return false;}));
    assert(gate.check(live,4,false,3001,false,use));
    assert(gate.check(live,4,false,4600,false,use));
    puts("Chem policy passed");
}
