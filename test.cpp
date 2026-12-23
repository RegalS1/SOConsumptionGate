#include "Gate.h"
#include <cassert>
#include <cstdio>
using namespace so;
int main() {
    for(int t=0;t<=100;++t) for(int p=0;p<=100;++p) {
        assert(eligible(p,t) == (100-p >= 100-t));
        for(int maxDebt: {256,180}) {
            const int pool = -(100-p)*maxDebt/100;
            const double bar = 100*(1+double(pool)/maxDebt);
            assert(bar-p > -0.00001 && bar-p < 0.56);
        }
    }
    assert(classify(true,true,false)==Kind::drink);
    assert(classify(false,true,true)==Kind::food);
    Gate gate;
    int calls=0;
    State s{70,30,0};
    auto read=[&]{return s;};
    auto consume=[&]{++calls;return true;};
    auto eat=[&]{return gate.attempt(Kind::food,1,read,consume);};
    assert(!eat());
    s.remaining=31;
    assert(!eat() && calls==0);
    s.remaining=30;
    assert(eat() && !eat() && calls==1);
    assert(gate.attempt(Kind::drink,2,read,consume));
    assert(!gate.attempt(Kind::drink,3,read,consume));
    assert(gate.attempt(Kind::other,4,read,consume));
    s={100,30,1};
    assert(!eat());
    s={29,30,1};
    assert(!gate.attempt(Kind::food,1,read,[]{return false;}));
    assert(eat());
    assert(gate.attempt(Kind::food,5002,read,consume));
    s.remaining=-1;
    assert(eat() && eat());
    s={30,30,2};
    assert(gate.attempt(Kind::food,1,read,[&]{return !eat();}));
    gate.reset();
    assert(eat());
    puts("Gate tests passed");
}
