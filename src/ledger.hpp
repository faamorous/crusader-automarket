#pragma once
#include "settings.hpp"
#include <algorithm>

namespace ledger {
struct Product {const char* id; const wchar_t* label;};
inline constexpr Product items[]={
    {"wood",L"Дерево"},{"stone",L"Камінь"},{"iron",L"Залізо"},{"pitch",L"Смола"},
    {"bread",L"Хліб"},{"cheese",L"Сир"},{"fruit",L"Фрукти"},{"meat",L"М’ясо"},
    {"wheat",L"Пшениця"},{"flour",L"Борошно"},{"hops",L"Хміль"},{"ale",L"Ель"},
    {"bows",L"Луки"},{"crossbows",L"Арбалети"},{"spears",L"Списи"},{"pikes",L"Піки"},
    {"maces",L"Булави"},{"swords",L"Мечі"},{"leather armor",L"Шкір. броня"},{"metal armor",L"Лати"}
};
inline constexpr const wchar_t* tabs[]={L"Матеріали",L"Харчі",L"Сировина",L"Зброя",L"Арсенал",L"Обране"};
inline constexpr int W=632,H=360,first=116,rowH=49;
inline int step(bool shift,bool ctrl){return ctrl?50:shift?10:1;}
using Rule=std::map<std::string,int>;
inline void set(Rule& r,bool sale,int value){
    int lo=sale?r.at("buy"):0, hi=sale?500:r.at("sale");
    r.at(sale?"sale":"buy")=std::clamp(value,lo,hi);
}
struct Page {
    int tab=0, page=0;
    int list[20]{},count=0;
    void refresh(const settings::Limits& rules){
        count=0;
        for(int i=0;i<20;i++){
            auto p=rules.find(items[i].id);
            if(p==rules.end()) continue;
            if(tab==5 ? p->second.at("favorite")!=0 : i/4==tab) list[count++]=i;
        }
        page=std::clamp(page,0,count?(count-1)/4:0);
    }
    int item(int row) const{
        int i=page*4+row;
        return row>=0 && row<4 && i<count?list[i]:-1;
    }
};
}
