#include "../src/trade_policy.hpp"
#include <cassert>
#include <iostream>
int main() {
    using namespace trade;
    Guard g;
    assert(g.decide(50,50,51)==Action::none);
    assert(g.decide(51,50,51)==Action::none);
    assert(g.decide(-1,50,51)==Action::none);
    assert(g.decide(49,50,51)==Action::buy);
    g.observe(Action::buy,49,54);
    for(int t=0;t<100;t++) assert(g.decide(54,50,51)==Action::none);
    assert(g.decide(55,50,51)==Action::sell);
    g.observe(Action::sell,55,49);
    assert(g.decide(49,50,51)==Action::none);
    assert(g.decide(49,51,70)==Action::buy);
    g.observe(Action::buy,49,49);
    assert(g.decide(49,51,70)==Action::buy);
    assert(g.decide(52,70,51)==Action::none);
    std::cout<<"Trade tests passed\n";
}
