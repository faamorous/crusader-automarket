#include "ledger.hpp"
#include "menu.hpp"
#include "file_log.hpp"
#include <windowsx.h>

namespace Menu {
using namespace ledger;
namespace {
#include "ledger_icons.inc"
HWND window{};
settings::Limits* limits{};
Stock stock{};
void (*save)(){};
Page page;
int left=-1,top=0,dx=0,dy=0;
bool english=false,paused=false;
bool opened=false,drag=false,pressed=false,confirmReset=false;
int edit=-1;
bool editSale=false;
std::wstring digits;
HFONT titleFont{},body{},bold{},labelFont{},symbol{};
constexpr int buyX=254,sellX=411,tabX=16,tabW=100;
constexpr COLORREF paper=RGB(245,223,179),ink=RGB(60,33,18),border=RGB(156,105,52),
    gold=RGB(211,156,70),wood=RGB(81,43,25),cream=RGB(255,240,202),green=RGB(47,100,48);

const wchar_t* tr(const wchar_t* ua,const wchar_t* en){return english?en:ua;}
constexpr const wchar_t* namesEN[]={
    L"Wood",L"Stone",L"Iron",L"Pitch",L"Bread",L"Cheese",L"Fruit",L"Meat",
    L"Wheat",L"Flour",L"Hops",L"Ale",L"Bows",L"Crossbows",L"Spears",L"Pikes",
    L"Maces",L"Swords",L"Leather",L"Plate armor"
};
constexpr const wchar_t* tabsEN[]={L"Materials",L"Food",L"Farming",L"Weapons",L"Armory",L"Favorites"};
// UI preferences are independent of market settings, so an older DLL can still
// read the v2 limits. Pause lasts until resumed or the game process exits.
std::filesystem::path uiFile;
void saveUI(){
    if(uiFile.empty())return;
    try {
        auto tmp=uiFile;
        tmp+=".tmp";
        std::ofstream out(tmp);
        out<<left<<' '<<top<<' '<<int(english)<<'\n';
        out.close();
        if(!out) throw std::runtime_error("write");
        std::filesystem::rename(tmp,uiFile);
    } catch(...) { market_log::event("Cannot save automarket-ui.txt","WARN"); }
}
void loadUI(){
    wchar_t path[MAX_PATH]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n || n>=MAX_PATH)return;
    try {
        uiFile=std::filesystem::path(path).parent_path()/L"automarket-ui.txt";
        std::ifstream in(uiFile);
        int x,y,lang;
        if(in>>x>>y>>lang && x>=-1 && y>=0 && (lang==0 || lang==1)){
            left=x;top=y;english=lang!=0;
        }
    } catch(...) { market_log::event("Cannot load UI preferences","WARN"); }
}
void togglePause(){
    paused=!paused;
    market_log::event(paused?"Trading paused":"Trading resumed");
}
void layout(){
    RECT r{};
    GetClientRect(window,&r);
    if(left<0){left=(r.right-W)/2;top=(r.bottom-H)/2;}
    left=std::clamp(left,0,std::max(0,int(r.right)-W));
    top=std::clamp(top,0,std::max(0,int(r.bottom)-H));
}
Rule& rule(int i){return limits->at(items[i].id);}
void commit(){
    if(edit>=0 && !digits.empty()){
        int n=0;
        for(wchar_t c:digits) n=n*10+(c-L'0');
        ledger::set(rule(edit),editSale,n);
    }
    edit=-1;
    digits.clear();
}
void finish(){
    commit();
    save();
    confirmReset=false;
    opened=false;
    drag=false;
    market_log::event("Menu closed");
}
void change(int index,bool sale,int delta){
    auto& r=rule(index);
    ledger::set(r,sale,r.at(sale?"sale":"buy")+delta);
}
bool inside(int x,int y){return x>=0 && y>=0 && x<W && y<H;}
int rowAt(int y){return y<first?-1:page.item((y-first)/rowH);}
int stride(WPARAM w){return step((w&MK_SHIFT)!=0,(w&MK_CONTROL)!=0);}
void click(int x,int y,WPARAM flags){
    commit();
    if(x>=16 && x<110 && y>=317 && y<345){
        if(confirmReset){
            for(auto& [name,r]:*limits){
                r["sale"]=500; r["buy"]=0; r["enabled"]=1; r["favorite"]=0;
            }
            page.refresh(*limits);
        }
        confirmReset=!confirmReset;
        return;
    }
    confirmReset=false;
    if(y<46){
        if(x>=12 && x<75){english=!english;saveUI();return;}
        if(x>=457 && x<579){togglePause();return;}
        if(x>=582){finish();return;}
        drag=true;dx=x;dy=y;return;
    }
    if(y<83 && x>=tabX && x<tabX+6*tabW){
        page.tab=(x-tabX)/tabW;page.page=0;page.refresh(*limits);return;
    }
    if(y>=316){
        if(page.tab==5 && x>=514 && x<612){
            page.page+=x<562?-1:1;
            page.refresh(*limits);
        }
        return;
    }
    int i=rowAt(y);
    if(i<0)return;
    auto& r=rule(i);
    if(x>=12 && x<44){r["favorite"]=!r.at("favorite");page.refresh(*limits);return;}
    if(x>=570 && x<620){r["enabled"]=!r.at("enabled");return;}
    for(bool sale:{false,true}){
        int d=x-(sale?sellX:buyX);
        if(d<0 || d>=142)continue;
        if(d<34 || d>=108) change(i,sale,(d<34?-1:1)*stride(flags));
        else {edit=i;editSale=sale;}
        return;
    }
}
void box(HDC dc,int x,int y,int w,int h,COLORREF color){
    RECT r{x,y,x+w,y+h};
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void text(HDC dc,int x,int y,int w,int h,const std::wstring& s,HFONT font,COLORREF c,bool alignLeft=false){
    RECT r{x,y,x+w,y+h};
    SelectObject(dc,font);
    SetTextColor(dc,c);
    DrawTextW(dc,s.c_str(),-1,&r,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|(alignLeft?DT_LEFT:DT_CENTER));
}
void tile(HDC dc,int x,int y,int w,int h,COLORREF color){
    box(dc,x,y,w,h,ink);
    box(dc,x+1,y+1,w-2,h-2,border);
    box(dc,x+1,y+1,w-2,h-4,cream);
    box(dc,x+2,y+3,w-4,h-6,color);
}
void field(HDC dc,int x,int y,int i,bool sale){
    bool active=edit==i && editSale==sale;
    int n=rule(i).at(sale?"sale":"buy");
    tile(dc,x,y,33,32,RGB(221,183,122));
    tile(dc,x+109,y,33,32,RGB(221,183,122));
    text(dc,x,y-1,33,32,L"−",bold,ink);
    text(dc,x+109,y-1,33,32,L"+",bold,ink);
    box(dc,x+35,y,72,32,active?green:border);
    box(dc,x+37,y+2,68,28,active?RGB(255,255,239):cream);
    text(dc,x+35,y,72,32,active?digits+L"|":std::to_wstring(n),bold,ink);
}
void paint(HDC dc){
    SetBkMode(dc,TRANSPARENT);
    box(dc,0,0,W,H,ink);
    box(dc,2,2,W-4,H-4,gold);
    box(dc,4,4,W-8,H-8,wood);
    box(dc,9,46,W-18,H-55,border);
    box(dc,11,48,W-22,H-59,paper);
    text(dc,60,2,512,42,tr(L"Автоторгівля",L"AutoMarket"),titleFont,cream);
    tile(dc,14,8,58,31,wood);
    text(dc,14,7,58,31,tr(L"EN",L"UA"),bold,cream);
    tile(dc,458,8,119,31,paused?RGB(142,49,22):green);
    text(dc,458,7,119,31,paused?tr(L"F8  Пауза",L"F8  Paused"):tr(L"F8  Активно",L"F8  Active"),labelFont,cream);
    tile(dc,583,8,34,31,wood);
    text(dc,583,6,34,32,L"×",bold,cream);
    for(int i=0;i<6;i++){
        int x=tabX+i*tabW;
        tile(dc,x,51,99,30,i==page.tab?wood:RGB(224,190,133));
        text(dc,x,50,99,30,tr(tabs[i],tabsEN[i]),labelFont,i==page.tab?cream:ink);
    }
    text(dc,38,83,128,32,tr(L"Ресурс",L"Goods"),bold,ink);
    text(dc,179,83,73,32,tr(L"Запас",L"Stock"),body,ink);
    text(dc,buyX,83,142,32,tr(L"Купити до",L"Buy below"),body,ink);
    text(dc,sellX,83,142,32,tr(L"Продати понад",L"Sell above"),body,ink);
    text(dc,563,83,55,32,tr(L"Авто",L"Auto"),labelFont,ink);
    BITMAPINFO bmp{};
    auto& bi=bmp.bmiHeader;
    bi.biSize=sizeof(bi);bi.biWidth=44;bi.biHeight=-38;
    bi.biPlanes=1;bi.biBitCount=32;bi.biCompression=BI_RGB;
    for(int row=0;row<4;row++){
        int i=page.item(row),y=first+row*rowH;
        box(dc,13,y-1,W-26,1,border);
        if(i<0)continue;
        const auto& r=rule(i);
        int amount=stock(items[i].id);
        bool enabled=r.at("enabled"),favorite=r.at("favorite");
        COLORREF c=enabled?ink:RGB(127,104,75);
        text(dc,13,y,30,48,favorite?L"★":L"☆",symbol,favorite?RGB(166,86,3):border);
        SetDIBitsToDevice(dc,44,y+5,44,38,0,0,0,38,icons[i],&bmp,DIB_RGB_COLORS);
        text(dc,91,y,93,48,tr(items[i].label,namesEN[i]),labelFont,c,true);
        COLORREF shade=!enabled?c:amount>r.at("sale")?green:amount<r.at("buy")?RGB(161,58,25):ink;
        text(dc,182,y,68,48,std::to_wstring(amount),bold,shade);
        field(dc,buyX,y+8,i,false);
        field(dc,sellX,y+8,i,true);
        tile(dc,575,y+8,32,32,enabled?green:paper);
        if(enabled)text(dc,575,y+6,32,32,L"✓",symbol,cream);
    }
    if(!page.count)text(dc,22,155,W-44,80,tr(L"Натисни зірку біля ресурсу, щоб додати його сюди",L"Click a star next to a resource to add it here"),body,ink);
    box(dc,13,312,W-26,1,border);
    tile(dc,16,317,94,28,confirmReset?RGB(130,47,20):paper);
    text(dc,16,316,94,28,confirmReset?tr(L"Так, скинути",L"Confirm"):tr(L"Скинути",L"Reset"),labelFont,confirmReset?cream:ink);
    text(dc,119,315,391,33,confirmReset?tr(L"Скинути всі ліміти та обране?",L"Reset all limits and favorites?"):
         edit>=0?tr(L"0–500    Enter — зберегти    Esc — скасувати",L"0–500    Enter to save    Esc to cancel"):
         tr(L"Shift ±10     Ctrl ±50     Колесо ±1     Клік — ввід",L"Shift ±10     Ctrl ±50     Wheel ±1     Click to edit"),labelFont,ink,true);
    if(page.tab==5 && page.count>4){
        tile(dc,515,317,46,28,paper);tile(dc,565,317,46,28,paper);
        text(dc,515,316,46,28,L"←",bold,ink);
        text(dc,565,316,46,28,L"→",bold,ink);
    }
}
} // namespace

void Init(HWND hwnd,settings::Limits& table,Stock read,void (*persist)()){
    loadUI();
    window=hwnd;limits=&table;stock=read;save=persist;page.refresh(table);
    auto font=[](int height,int weight,const wchar_t* family){
        return CreateFontW(-height,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,family);
    };
    titleFont=font(30,FW_BOLD,L"Georgia");
    body=font(18,FW_BOLD,L"Cambria");
    labelFont=font(15,FW_BOLD,L"Segoe UI");
    bold=font(21,FW_BOLD,L"Cambria");
    symbol=font(21,FW_NORMAL,L"Segoe UI Symbol");
}
void Uninit(){for(auto f:{titleFont,body,bold,labelFont,symbol}) if(f)DeleteObject(f);}
bool IsPaused(){return paused;}
bool IsOpenMenu(){return opened;}
void Draw(HDC dest){
    layout();
    HDC dc=CreateCompatibleDC(dest);
    if(!dc)return;
    HBITMAP buf=CreateCompatibleBitmap(dest,W,H);
    if(buf){
        HGDIOBJ old=SelectObject(dc,buf);
        paint(dc);
        BitBlt(dest,left,top,W,H,dc,0,0,SRCCOPY);
        SelectObject(dc,old);
        DeleteObject(buf);
    }
    DeleteDC(dc);
}

LRESULT ImplWin32_WndProcHandler(WNDPROC original,HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_DESTROY || msg==WM_CLOSE){
        commit();save();
        if(msg==WM_DESTROY){opened=false;Uninit();}
    }
    if(w==VK_F8 && (msg==WM_KEYDOWN || msg==WM_KEYUP)){
        if(msg==WM_KEYDOWN && !(l&(1L<<30)))togglePause();
        return 0;
    }
    if(msg==WM_KEYDOWN && w=='M'){
        if(l&(1L<<30))return 0;
        if(opened)finish();
        else {opened=true;page.refresh(*limits);layout();market_log::event("Menu opened");}
        return 0;
    }
    if(msg==WM_CAPTURECHANGED || msg==WM_KILLFOCUS){drag=false;pressed=false;}
    if(msg==WM_LBUTTONUP && pressed){
        if(drag)saveUI();
        pressed=false;drag=false;
        if(GetCapture()==hwnd)ReleaseCapture();
        save();return 0;
    }
    if(opened){
        if(msg==WM_KEYDOWN && w==VK_ESCAPE){
            if(confirmReset)confirmReset=false;
            else if(edit>=0){edit=-1;digits.clear();}
            else finish();
            return 0;
        }
        if(edit>=0){
            if(msg==WM_CHAR || msg==WM_KEYUP)return 0;
            if(msg==WM_KEYDOWN){
                if(w==VK_RETURN){commit();save();}
                else if(w==VK_BACK){if(!digits.empty()) digits.pop_back();}
                else {
                    if(w>=VK_NUMPAD0 && w<=VK_NUMPAD9) w=w-VK_NUMPAD0+'0';
                    if(w>='0' && w<='9' && digits.size()<3) digits+=wchar_t(w);
                }
                return 0;
            }
        }
        POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        if(msg==WM_MOUSEWHEEL) ScreenToClient(hwnd,&pt);
        int x=pt.x-left,y=pt.y-top;
        if(msg==WM_MOUSEMOVE && drag){
            left=std::max(0,int(pt.x)-dx);top=int(pt.y)-dy;layout();return 0;
        }
        if((msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) && inside(x,y)){
            pressed=true;
            SetCapture(hwnd);
            click(x,y,w);
            return 0;
        }
        if(msg==WM_MOUSEWHEEL && inside(x,y)){
            int i=rowAt(y);
            if(i>=0 && ((x>=buyX && x<buyX+142) || (x>=sellX && x<sellX+142))){
                commit();
                change(i,x>=sellX,(GET_WHEEL_DELTA_WPARAM(w)>0?1:-1)*stride(w));
                save();
            }
            return 0;
        }
    }
    return CallWindowProc(original,hwnd,msg,w,l);
}
} // namespace Menu
