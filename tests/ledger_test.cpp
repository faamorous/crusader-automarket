#include "../src/ledger.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace ledger;
    settings::Limits limits;
    for(auto p:items)limits[p.id]={{"sale",500},{"buy",0},{"enabled",1},{"favorite",0}};
    assert(limits.size()==20);
    Page p;
    for(int tab=0;tab<5;tab++){
        p.tab=tab;p.refresh(limits);
        for(int i=0;i<4;i++)assert(p.item(i)==4*tab+i);
        assert(p.item(-1)==-1 && p.item(4)==-1);
    }
    p.tab=5;p.refresh(limits);assert(!p.count);
    for(int i=0;i<5;i++)limits.at(items[i].id)["favorite"]=1;
    p.page=1;p.refresh(limits);assert(p.item(0)==4 && p.item(1)==-1);
    limits.at("bread")["favorite"]=0;p.refresh(limits);assert(p.page==0);
    auto& r=limits.at("wood");
    ledger::set(r,true,150);ledger::set(r,false,200);assert(r.at("buy")==150);
    ledger::set(r,true,70);assert(r.at("sale")==150);
    ledger::set(r,true,700);assert(r.at("sale")==500);
    ledger::set(r,false,-1);assert(!r.at("buy"));
    assert(step(false,false)==1 && step(true,false)==10 && step(true,true)==50);
    settings::Limits old{{"wood",r}};
    assert(settings::parse(R"({"version":1,"resources":{"wood":{"sellAbove":123,"buyBelow":20}}})",old));
    assert(old.at("wood").at("sale")==123 && old.at("wood").at("enabled")==1);
    std::cout<<"Ledger tests passed\n";
}
