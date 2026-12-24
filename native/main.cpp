#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <utility>
#include <cstdint>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <set>
#include <array>
#include <cwchar>
#include <algorithm>
#include "macro.hpp"
#include "timing.hpp"

using namespace automator;
using Clock=std::chrono::steady_clock;
enum Id { REC=101, PLAY, STOP, SAVE, OPEN, CLICK, INTERVAL, COUNT, SPEED, REPEAT, STATUS, BUTTON, TOP, COUNTDOWN, HK_REC, HK_PLAY, HK_STOP, APPLY_KEYS, TRAY_BUTTON, LIBRARY, STATS, TITLE, MACRO_NAME, CLICK_HK, HK_CLICK, TAB_MACRO, TAB_CLICKER, TAB_SETTINGS, VERSION_LABEL, SECTION_TEXT, HELP_TEXT };
constexpr UINT FINISHED=WM_APP+1, TRAY_MESSAGE=WM_APP+2;
constexpr UINT_PTR STATS_TIMER=1;
constexpr COLORREF BG=RGB(17,23,32), PANEL=RGB(29,39,51), TEXT=RGB(232,239,247),
    MUTED=RGB(154,172,190), ACCENT=RGB(87,221,195), EDGE=RGB(47,61,77), RED=RGB(193,67,81);
HBRUSH bgBrush{},panelBrush{}; HFONT font{},titleFont{};
HICON appIcon{},smallIcon{};
std::array<std::vector<HWND>,3> pages;
int activePage=0,buildingPage=-1;
void setPage(int page);
HANDLE stopEvent{},waitTimer{};
NOTIFYICONDATAW tray{}; bool inTray=false; UINT taskbarCreated{};
HWND stats{},countdownBox{},recKeyBox{},playKeyBox{},stopKeyBox{},clickKeyBox{},macroName{};
int recordKey=VK_F8,playKey=VK_F9,stopKey=VK_F10,clickKey=VK_F7,mouseButton=1;
std::atomic<std::uint64_t> cycles{0};
Clock::time_point started{},countdownEnds{};
bool modal=false, clickMode=false;
std::filesystem::path libraryPath,settingsPath;
std::wstring keyName(int key){return L"F"+std::to_wstring(key-VK_F1+1);}
bool reserved(int key){return key==recordKey||key==playKey||key==stopKey||key==clickKey;}
void updateLabels();
void restoreWindow();
void updateStats();
void saveSettings();
HWND window{},status{},intervalBox{},countBox{},speedBox{},repeatBox{},buttonBox{};
HHOOK keyboardHook{},mouseHook{};
Macro macro;
Clock::time_point lastEvent{},lastMove{};
std::int64_t recordedUs=0;
bool recording=false;
std::thread worker;
std::atomic<bool> running{false},cancel{false};
std::mutex waitMutex;
std::condition_variable wake;
std::atomic<std::uint64_t> actions{0};
std::atomic<bool> failed{false};
bool hotkeysOK=false;

void message(const wchar_t* s) { SetWindowTextW(status,s); }
void refresh() {
    const bool busy=running.load()||recording;
    for(int id:{REC,PLAY,SAVE,OPEN,CLICK,INTERVAL,COUNT,SPEED,REPEAT,BUTTON,COUNTDOWN,HK_REC,HK_PLAY,HK_STOP,HK_CLICK,APPLY_KEYS,TRAY_BUTTON,LIBRARY})
        EnableWindow(GetDlgItem(window,id),!busy);
    EnableWindow(GetDlgItem(window,STOP),busy);
    if(!hotkeysOK)for(int id:{REC,PLAY,CLICK})EnableWindow(GetDlgItem(window,id),FALSE);
    InvalidateRect(window,nullptr,FALSE);
}
void error(const wchar_t* s) { bool old=modal;modal=true;MessageBoxW(window,s,L"Automator",MB_ICONWARNING|MB_OK);modal=old; }
bool confirm(const wchar_t* s,const wchar_t* title) {
    modal=true;int result=MessageBoxW(window,s,title,MB_OKCANCEL|MB_ICONINFORMATION);modal=false;
    return result==IDOK;
}
void requestStop() {
    {std::lock_guard<std::mutex> lock(waitMutex);cancel=true;}
    if(stopEvent)SetEvent(stopEvent);wake.notify_all();
}
void endRecording() {
    if(!recording) return;
    recording=false;
    if(keyboardHook) UnhookWindowsHookEx(keyboardHook);
    if(mouseHook) UnhookWindowsHookEx(mouseHook);
    keyboardHook=mouseHook=nullptr;
    std::wstring msg=L"Ready | "+std::to_wstring(macro.size())+L" events recorded";
    KillTimer(window,STATS_TIMER);message(msg.c_str()); updateStats(); refresh();
}
void append(char type,int a,int b) {
    if(!recording) return;
    if(macro.size()>=max_events) { endRecording(); return; }
    auto now=Clock::now();
    auto delay=std::chrono::duration_cast<std::chrono::microseconds>(now-lastEvent).count();
    if(delay>max_delay||recordedUs+delay>max_duration) {endRecording();return;}
    Event e{delay,type,a,b};
    if(!valid(e)) return;
    macro.push_back(e); recordedUs+=delay;lastEvent=now;
}
LRESULT CALLBACK keys(int code,WPARAM w,LPARAM l) {
    if(code==HC_ACTION && recording) {
        auto k=reinterpret_cast<KBDLLHOOKSTRUCT*>(l);
        if(!(k->flags&LLKHF_INJECTED) && !reserved(static_cast<int>(k->vkCode))) {
            if(w==WM_KEYDOWN||w==WM_SYSKEYDOWN) append('K',k->vkCode,(k->flags&LLKHF_EXTENDED)?1:0);
            if(w==WM_KEYUP||w==WM_SYSKEYUP) append('R',k->vkCode,(k->flags&LLKHF_EXTENDED)?1:0);
        }
    }
    return CallNextHookEx(nullptr,code,w,l);
}
LRESULT CALLBACK mouse(int code,WPARAM w,LPARAM l) {
    if(code==HC_ACTION && recording) {
        auto m=reinterpret_cast<MSLLHOOKSTRUCT*>(l);
        if(!(m->flags&LLMHF_INJECTED)) {
            auto now=Clock::now();
            if(w==WM_MOUSEMOVE) {
                if(now-lastMove>=std::chrono::milliseconds(10)) { append('M',m->pt.x,m->pt.y);lastMove=now; }
            } else {
                int button=0; char kind=0;
                switch(w) {
                    case WM_LBUTTONDOWN:button=1;kind='D';break;
                    case WM_LBUTTONUP:button=1;kind='U';break;
                    case WM_RBUTTONDOWN:button=2;kind='D';break;
                    case WM_RBUTTONUP:button=2;kind='U';break;
                    case WM_MBUTTONDOWN:button=3;kind='D';break;
                    case WM_MBUTTONUP:button=3;kind='U';break;
                }
                if(button) {append('M',m->pt.x,m->pt.y);append(kind,button,0);}
                else if(w==WM_MOUSEWHEEL) {append('M',m->pt.x,m->pt.y);append('W',static_cast<short>(HIWORD(m->mouseData)),0);}
            }
        }
    }
    return CallNextHookEx(nullptr,code,w,l);
}
void startRecord() {
    if(recording||running||!hotkeysOK||modal) return;
    restoreWindow();setPage(0);
    if(!confirm((L"Record keyboard and mouse input locally? Avoid passwords and other sensitive information. Press "+keyName(stopKey)+L" to stop.").c_str(),L"Start recording"))return;
    try { macro.reserve(max_events); } catch(...) { error(L"Not enough memory to record."); return; }
    auto h=GetModuleHandleW(nullptr);
    keyboardHook=SetWindowsHookExW(WH_KEYBOARD_LL,keys,h,0);
    mouseHook=SetWindowsHookExW(WH_MOUSE_LL,mouse,h,0);
    if(!keyboardHook||!mouseHook) {
        if(keyboardHook)UnhookWindowsHookEx(keyboardHook);
        if(mouseHook)UnhookWindowsHookEx(mouseHook);
        keyboardHook=mouseHook=nullptr;error(L"Unable to register input hooks.");return;
    }
    macro.clear();recordedUs=0;actions=0;cycles=0;lastMove=lastEvent=Clock::now();recording=true;
    SetWindowTextW(macroName,L"Unsaved recording");started=Clock::now();
    message((L"Recording  /  "+keyName(stopKey)+L" stops").c_str());
    SetTimer(window,STATS_TIMER,250,nullptr);updateStats();refresh();
}
bool send(const Event& e) {
    INPUT i{};
    if(e.type=='K'||e.type=='R') {
        i.type=INPUT_KEYBOARD;i.ki.wVk=static_cast<WORD>(e.a);
        i.ki.dwFlags=(e.type=='R'?KEYEVENTF_KEYUP:0)|(e.b?KEYEVENTF_EXTENDEDKEY:0);
    } else {
        i.type=INPUT_MOUSE;
        if(e.type=='M') {
            int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
            int w=std::max(2,GetSystemMetrics(SM_CXVIRTUALSCREEN)),h=std::max(2,GetSystemMetrics(SM_CYVIRTUALSCREEN));
            if(e.a<x||e.a>=x+w||e.b<y||e.b>=y+h)return false;
            i.mi.dx=static_cast<LONG>((e.a-x)*65535LL/(w-1));
            i.mi.dy=static_cast<LONG>((e.b-y)*65535LL/(h-1));
            i.mi.dwFlags=MOUSEEVENTF_MOVE|MOUSEEVENTF_ABSOLUTE|MOUSEEVENTF_VIRTUALDESK;
        } else if(e.type=='W') {i.mi.dwFlags=MOUSEEVENTF_WHEEL;i.mi.mouseData=static_cast<DWORD>(e.a);}
        else {
            constexpr DWORD down[]={0,MOUSEEVENTF_LEFTDOWN,MOUSEEVENTF_RIGHTDOWN,MOUSEEVENTF_MIDDLEDOWN};
            constexpr DWORD up[]={0,MOUSEEVENTF_LEFTUP,MOUSEEVENTF_RIGHTUP,MOUSEEVENTF_MIDDLEUP};
            i.mi.dwFlags=e.type=='D'?down[e.a]:up[e.a];
        }
    }
    return SendInput(1,&i,sizeof(i))==1;
}
bool until(Clock::time_point t) {
    if(cancel)return false;
    auto remaining=std::chrono::duration_cast<std::chrono::nanoseconds>(t-Clock::now()).count();
    if(remaining<=0)return !cancel;
    if(waitTimer&&stopEvent) {
        LARGE_INTEGER due{};due.QuadPart=-std::max<std::int64_t>(1,(remaining+99)/100);
        if(SetWaitableTimer(waitTimer,&due,0,nullptr,nullptr,FALSE)) {
            HANDLE handles[]={stopEvent,waitTimer};
            DWORD result=WaitForMultipleObjects(2,handles,FALSE,INFINITE);
            if(result==WAIT_OBJECT_0)return false;
            if(result==WAIT_OBJECT_0+1)return !cancel;
        }
    }
    std::unique_lock<std::mutex> lock(waitMutex);
    wake.wait_until(lock,t,[]{return cancel.load();});
    return !cancel.load();
}
struct Held {
    std::set<std::pair<int,int>> keys;
    std::set<int> buttons;
    bool apply(const Event& e) {
        if(!send(e))return false;
        if(e.type=='K') keys.insert({e.a,e.b});
        if(e.type=='R') keys.erase({e.a,e.b});
        if(e.type=='D') buttons.insert(e.a);
        if(e.type=='U') buttons.erase(e.a);
        return true;
    }
    ~Held(){for(auto k:keys)send({0,'R',k.first,k.second});for(int b:buttons)send({0,'U',b,0});}
};
int number(HWND h,int lo,int hi) {
    wchar_t s[64]{};GetWindowTextW(h,s,64);wchar_t* end=nullptr;
    long v=wcstol(s,&end,10);
    if(end==s||*end||v<lo||v>hi) throw std::runtime_error("Invalid number");
    return static_cast<int>(v);
}
void beginWorker(Macro events,int loops,double speed,int interval,int button,int countdown) {
    if(running||recording||!hotkeysOK||modal)return;
    if(worker.joinable())worker.join();
    if(loops==0&&!confirm((L"Repeat until stopped? Press "+keyName(stopKey)+L" at any time to cancel.").c_str(),L"Continuous automation")) return;
    restoreWindow();setPage(interval>0?1:0);
    cancel=false;failed=false;actions=0;cycles=0;running=true;clickMode=interval>0;
    if(stopEvent)ResetEvent(stopEvent);
    started=Clock::now();countdownEnds=started+std::chrono::seconds(countdown);
    message(L"Preparing");refresh();SetTimer(window,STATS_TIMER,250,nullptr);updateStats();
    try {
        worker=std::thread([events=std::move(events),loops,speed,interval,button]{
            // Create a native high-resolution timer when available; no global timer-resolution changes.
            waitTimer=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_ALL_ACCESS);
            if(!waitTimer)waitTimer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
            try {
                if(until(countdownEnds)) {
                    auto next=Clock::now();
                    for(std::uint64_t r=0;repeat_pending(r,loops)&&!cancel&&!failed;r++) {
                        Held held;
                        if(interval>0) {
                            if(!until(next))break;
                            if(!held.apply({0,'D',button,0})||!held.apply({0,'U',button,0}))failed=true;
                            else {++actions;++cycles;}
                            // Skip missed click deadlines instead of emitting a burst.
                            next=next_click(next,Clock::now(),std::chrono::milliseconds(interval));
                        } else {
                            next=Clock::now();
                            for(auto& e:events) {
                                next+=std::chrono::microseconds(scaled_delay(e.us,speed));
                                if(!until(next))break;
                                if(!held.apply(e)){failed=true;break;}
                                ++actions;
                            }
                            if(!cancel&&!failed)++cycles;
                            // Prevent a zero-delay continuous macro from saturating a CPU.
                            if(loops==0&&!until(Clock::now()+std::chrono::milliseconds(10)))break;
                        }
                    }
                }
            }catch(...){failed=true;}
            if(waitTimer){CancelWaitableTimer(waitTimer);CloseHandle(waitTimer);waitTimer=nullptr;}
            PostMessageW(window,FINISHED,0,0);
        });
    } catch(...) {
        running=false;KillTimer(window,STATS_TIMER);refresh();error(L"Could not create playback thread.");
    }
}
void play() {
    if(recording||running||modal)return;
    if(macro.empty()){error(L"Record or open a macro first.");return;}
    try{validate(macro);
        for(const auto& e:macro)if((e.type=='K'||e.type=='R')&&reserved(e.a)){
            error(L"This macro contains an active hotkey. Change the hotkey before playing.");return;
        }
        int repeat=number(repeatBox,0,1000);
        int pct=number(speedBox,25,400);int cd=number(countdownBox,0,30);
        beginWorker(macro,repeat,pct/100.0,0,0,cd);
    }catch(...){error(L"Use 0–1000 repetitions, 25–400% speed and 0–30 seconds countdown.");}
}
void clicker() {
    if(recording||running||modal)return;
    try{int interval=number(intervalBox,1,3600000),count=number(countBox,0,1000000);
        int cd=number(countdownBox,0,30);beginWorker({},count,1,interval,mouseButton,cd);
    }catch(...){error(L"Use 1–3600000 ms, 0–1000000 clicks and 0–30 seconds countdown.");}
}
void updateStats() {
    auto now=Clock::now();
    if(recording){
        auto secs=std::chrono::duration_cast<std::chrono::seconds>(now-started).count();
        SetWindowTextW(stats,(std::to_wstring(macro.size())+L" events   /   "+std::to_wstring(secs)+L" s recorded").c_str());
    }else if(running){
        if(cancel)message(L"Stopping...");
        else if(now<countdownEnds){
            auto n=std::chrono::duration_cast<std::chrono::milliseconds>(countdownEnds-now).count();
            message((L"Starting in "+std::to_wstring((n+999)/1000)+L" s  /  "+keyName(stopKey)+L" stops").c_str());
        }else{
            message((std::wstring(clickMode?L"Clicking":L"Playing")+L"  /  "+keyName(stopKey)+L" stops").c_str());
        }
        auto secs=std::max<std::int64_t>(0,std::chrono::duration_cast<std::chrono::seconds>(now-countdownEnds).count());
        SetWindowTextW(stats,(std::to_wstring(actions.load())+(clickMode?L" clicks":L" events")+L"   /   "+std::to_wstring(cycles.load())+(clickMode?L" completed":L" loops")+L"   /   "+std::to_wstring(secs)+L" s").c_str());
    }else if(actions.load()==0){
        SetWindowTextW(stats,(std::to_wstring(macro.size())+L" events loaded").c_str());
    }
}
void fileDialog(bool saving) {
    if(recording||running||modal)return;
    wchar_t path[32768]{};OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=window;
    o.lpstrFilter=L"Automator macro (*.automacro)\0*.automacro\0All files\0*.*\0";
    o.lpstrInitialDir=libraryPath.empty()?nullptr:libraryPath.c_str();
    o.lpstrFile=path;o.nMaxFile=32768;o.lpstrDefExt=L"automacro";
    o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    modal=true;BOOL result=saving?GetSaveFileNameW(&o):GetOpenFileNameW(&o);modal=false;if(!result)return;
    try{if(saving){
        std::filesystem::path target(path), temp=target;
        temp+=L".tmp."+std::to_wstring(GetCurrentProcessId());
        try{save(temp,macro);if(!MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Replace failed");}
        catch(...){std::error_code ec;std::filesystem::remove(temp,ec);throw;}
        message(L"Macro saved");
    }else{macro=load(path);actions=0;message(L"Macro opened");}SetWindowTextW(macroName,std::filesystem::path(path).filename().c_str());updateStats();}
    catch(...){error(L"Could not read or save macro. Check the file format and permissions.");}
}
void updateLabels(){
    SetWindowTextW(GetDlgItem(window,REC),(L"Record  /  "+keyName(recordKey)).c_str());
    SetWindowTextW(GetDlgItem(window,PLAY),(L"Play  /  "+keyName(playKey)).c_str());
    SetWindowTextW(GetDlgItem(window,STOP),(L"Stop  /  "+keyName(stopKey)).c_str());
    SetWindowTextW(GetDlgItem(window,CLICK),(L"Start clicker  /  "+keyName(clickKey)).c_str());
    for(auto item:std::array<std::pair<HWND,int>,4>{{{recKeyBox,recordKey},{playKeyBox,playKey},{stopKeyBox,stopKey},{clickKeyBox,clickKey}}})
        SetWindowTextW(item.first,std::to_wstring(item.second-VK_F1+1).c_str());
}
void unregisterKeys(){for(int id:{REC,PLAY,STOP,CLICK_HK})UnregisterHotKey(window,id);}
bool registerKeys(int r,int p,int s,int c){
    if(!RegisterHotKey(window,STOP,MOD_NOREPEAT,s))return false;
    if(RegisterHotKey(window,REC,MOD_NOREPEAT,r)&&RegisterHotKey(window,PLAY,MOD_NOREPEAT,p)&&RegisterHotKey(window,CLICK_HK,MOD_NOREPEAT,c))return true;
    unregisterKeys();return false;
}
void applyKeys(){
    if(running||recording||modal)return;
    try{
        int r=VK_F1+number(recKeyBox,1,11)-1,p=VK_F1+number(playKeyBox,1,11)-1,s=VK_F1+number(stopKeyBox,1,11)-1,c=VK_F1+number(clickKeyBox,1,11)-1;
        if(std::set<int>{r,p,s,c}.size()!=4){error(L"Choose four different F-keys.");return;}
        unregisterKeys();
        if(registerKeys(r,p,s,c)){recordKey=r;playKey=p;stopKey=s;clickKey=c;hotkeysOK=true;saveSettings();message(L"Hotkeys applied");}
        else{
            hotkeysOK=registerKeys(recordKey,playKey,stopKey,clickKey);
            error(L"A hotkey is already in use. Choose different keys; automation remains disabled if the old keys could not be restored.");
            message(hotkeysOK?L"Previous hotkeys restored":L"Hotkey conflict - automation disabled");
        }
        updateLabels();refresh();
    }catch(...){error(L"Enter F-key numbers from 1 to 11.");}
}
void restoreWindow(){
    if(inTray){Shell_NotifyIconW(NIM_DELETE,&tray);inTray=false;ShowWindow(window,SW_SHOWNORMAL);}
    else if(IsIconic(window))ShowWindow(window,SW_RESTORE);
}
void minimizeTray(){
    if(running||recording||modal)return;
    tray={};tray.cbSize=sizeof(tray);tray.hWnd=window;tray.uID=1;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY_MESSAGE;
    tray.hIcon=smallIcon?smallIcon:LoadIconW(nullptr,IDI_APPLICATION);lstrcpynW(tray.szTip,L"Automator Quick - click to restore",128);
    if(Shell_NotifyIconW(NIM_ADD,&tray)){inTray=true;ShowWindow(window,SW_HIDE);}
    else error(L"Could not create tray icon.");
}
void initLibrary(){
    wchar_t path[MAX_PATH]{};
    if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,path))){
        libraryPath=std::filesystem::path(path)/L"Automator"/L"Macros";
        std::error_code ec;std::filesystem::create_directories(libraryPath,ec);
        if(ec)libraryPath.clear();else settingsPath=libraryPath.parent_path()/L"settings.ini";
    }
}
int configValue(const wchar_t* name,int fallback,int low,int high){
    if(settingsPath.empty())return fallback;
    UINT v=GetPrivateProfileIntW(L"Quick",name,fallback,settingsPath.c_str());
    return v>=static_cast<UINT>(low)&&v<=static_cast<UINT>(high)?static_cast<int>(v):fallback;
}
void loadSettings(){
    int r=configValue(L"Record",8,1,11),p=configValue(L"Play",9,1,11),s=configValue(L"Stop",10,1,11),c=configValue(L"Clicker",7,1,11);
    if(std::set<int>{r,p,s,c}.size()==4){recordKey=VK_F1+r-1;playKey=VK_F1+p-1;stopKey=VK_F1+s-1;clickKey=VK_F1+c-1;}
    auto set=[&](HWND field,const wchar_t* name,int fallback,int lo,int hi){
        SetWindowTextW(field,std::to_wstring(configValue(name,fallback,lo,hi)).c_str());
    };
    set(repeatBox,L"Loops",1,0,1000);set(speedBox,L"Speed",100,25,400);
    set(intervalBox,L"Interval",100,1,3600000);set(countBox,L"Clicks",100,0,1000000);
    set(countdownBox,L"Countdown",3,0,30);
    mouseButton=configValue(L"Button",1,1,3);
    const wchar_t* names[]={L"Left  > ",L"Right  > ",L"Middle  > "};
    SetWindowTextW(buttonBox,names[mouseButton-1]);
}
void saveSettings(){
    if(settingsPath.empty())return;
    auto put=[&](const wchar_t* key,int value){
        WritePrivateProfileStringW(L"Quick",key,std::to_wstring(value).c_str(),settingsPath.c_str());
    };
    put(L"Record",recordKey-VK_F1+1);put(L"Play",playKey-VK_F1+1);put(L"Stop",stopKey-VK_F1+1);put(L"Clicker",clickKey-VK_F1+1);
    put(L"Button",mouseButton);
    try{put(L"Loops",number(repeatBox,0,1000));}catch(...){}
    try{put(L"Speed",number(speedBox,25,400));}catch(...){}
    try{put(L"Interval",number(intervalBox,1,3600000));}catch(...){}
    try{put(L"Clicks",number(countBox,0,1000000));}catch(...){}
    try{put(L"Countdown",number(countdownBox,0,30));}catch(...){}
}
HWND control(const wchar_t* cls,const wchar_t* label,int x,int y,int w,int h,int id,DWORD style=0) {
    if(lstrcmpW(cls,L"BUTTON")==0)style|=BS_OWNERDRAW|WS_TABSTOP;
    HWND c=CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(id==TITLE?titleFont:font),TRUE);
    if(buildingPage>=0)pages[buildingPage].push_back(c);
    return c;
}
void setPage(int page){
    if(page<0||page>2)return;
    activePage=page;
    for(int i=0;i<3;i++){
        for(HWND item:pages[i])ShowWindow(item,i==activePage?SW_SHOW:SW_HIDE);
        HWND tab=GetDlgItem(window,TAB_MACRO+i);
        if(tab)InvalidateRect(tab,nullptr,TRUE);
    }
    InvalidateRect(window,nullptr,TRUE);
}
void drawButton(const DRAWITEMSTRUCT* d){
    if(d->CtlType!=ODT_BUTTON)return;
    auto r=d->rcItem;
    bool disabled=(d->itemState&ODS_DISABLED)!=0;
    bool tab=d->CtlID>=TAB_MACRO&&d->CtlID<=TAB_SETTINGS;
    bool current=tab&&static_cast<int>(d->CtlID-TAB_MACRO)==activePage;
    bool primary=d->CtlID==PLAY||d->CtlID==CLICK;
    COLORREF fill=disabled?RGB(24,31,41):current?PANEL:tab?BG:d->CtlID==STOP?RED:primary?ACCENT:PANEL;
    if(d->itemState&ODS_SELECTED)fill=RGB(56,75,91);
    HBRUSH brush=CreateSolidBrush(fill);FillRect(d->hDC,&r,brush);DeleteObject(brush);
    if(!tab){HBRUSH border=CreateSolidBrush(EDGE);FrameRect(d->hDC,&r,border);DeleteObject(border);}
    if(current){
        RECT indicator{r.left+10,r.bottom-3,r.right-10,r.bottom-1};
        HBRUSH accent=CreateSolidBrush(ACCENT);FillRect(d->hDC,&indicator,accent);DeleteObject(accent);
    }
    wchar_t caption[128]{};GetWindowTextW(d->hwndItem,caption,128);
    SetBkMode(d->hDC,TRANSPARENT);
    SetTextColor(d->hDC,disabled?MUTED:fill==ACCENT?BG:current?ACCENT:tab?MUTED:TEXT);
    SelectObject(d->hDC,font);DrawTextW(d->hDC,caption,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    if(d->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(d->hDC,&r);}
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(taskbarCreated&&m==taskbarCreated){if(inTray){inTray=false;ShowWindow(h,SW_SHOWNORMAL);}return 0;}
    switch(m) {
    case WM_CREATE:
        window=h;initLibrary();
        bgBrush=CreateSolidBrush(BG);panelBrush=CreateSolidBrush(PANEL);
        font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        titleFont=CreateFontW(-25,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        control(L"STATIC",L"Automator",60,14,220,30,TITLE);
        control(L"STATIC",L"QUICK  /  2.1.1",290,23,110,22,VERSION_LABEL);
        status=control(L"STATIC",L"Ready",18,56,378,20,STATUS);
        stats=control(L"STATIC",L"0 events loaded",18,79,378,20,STATS);

        control(L"BUTTON",L"Macro",18,110,126,32,TAB_MACRO);
        control(L"BUTTON",L"Clicker",144,110,126,32,TAB_CLICKER);
        control(L"BUTTON",L"Settings",270,110,126,32,TAB_SETTINGS);

        buildingPage=0;
        macroName=control(L"STATIC",L"No macro loaded",18,158,378,22,MACRO_NAME,SS_PATHELLIPSIS);
        control(L"BUTTON",L"Record",18,185,184,38,REC);
        control(L"BUTTON",L"Play",212,185,184,38,PLAY);
        control(L"BUTTON",L"Open",18,232,118,30,OPEN);
        control(L"BUTTON",L"Save",146,232,118,30,SAVE);
        control(L"BUTTON",L"Library",274,232,122,30,LIBRARY);
        control(L"STATIC",L"Loops (0 = forever)",18,275,184,19,SECTION_TEXT);
        control(L"STATIC",L"Speed (%)",212,275,184,19,SECTION_TEXT);
        repeatBox=control(L"EDIT",L"1",18,298,184,28,REPEAT,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        speedBox=control(L"EDIT",L"100",212,298,184,28,SPEED,WS_BORDER|ES_NUMBER|WS_TABSTOP);

        buildingPage=1;
        control(L"STATIC",L"Interval (ms)",18,158,184,20,SECTION_TEXT);
        control(L"STATIC",L"Clicks (0 = forever)",212,158,184,20,SECTION_TEXT);
        intervalBox=control(L"EDIT",L"100",18,181,184,30,INTERVAL,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        countBox=control(L"EDIT",L"100",212,181,184,30,COUNT,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        control(L"STATIC",L"Mouse button",18,224,180,20,SECTION_TEXT);
        buttonBox=control(L"BUTTON",L"Left  > ",212,220,184,31,BUTTON);
        control(L"BUTTON",L"Start clicker",18,267,378,42,CLICK);

        buildingPage=2;
        control(L"STATIC",L"Global hotkeys  /  F1–F11",18,158,378,20,SECTION_TEXT);
        for(int i=0;i<4;i++){const wchar_t* labels[]={L"Record",L"Play",L"Stop",L"Clicker"};control(L"STATIC",labels[i],18+i*96,184,90,20,SECTION_TEXT);}
        recKeyBox=control(L"EDIT",L"8",18,207,90,28,HK_REC,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        playKeyBox=control(L"EDIT",L"9",114,207,90,28,HK_PLAY,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        stopKeyBox=control(L"EDIT",L"10",210,207,90,28,HK_STOP,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        clickKeyBox=control(L"EDIT",L"7",306,207,90,28,HK_CLICK,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        control(L"BUTTON",L"Apply keys",18,245,378,32,APPLY_KEYS);
        control(L"BUTTON",L"Pin window",18,287,184,34,TOP);
        control(L"BUTTON",L"To tray",212,287,184,34,TRAY_BUTTON);

        buildingPage=-1;
        control(L"STATIC",L"Countdown (s)",18,358,112,20,SECTION_TEXT);
        countdownBox=control(L"EDIT",L"3",132,351,68,34,COUNTDOWN,WS_BORDER|ES_NUMBER|WS_TABSTOP);
        control(L"BUTTON",L"Stop",212,351,184,34,STOP);
        setPage(0);
        stopEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
        loadSettings();hotkeysOK=registerKeys(recordKey,playKey,stopKey,clickKey);
        updateLabels();if(!hotkeysOK)message(L"Hotkey conflict - change keys and apply.");
        refresh();return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{
        auto dc=reinterpret_cast<HDC>(w);
        int id=GetDlgCtrlID(reinterpret_cast<HWND>(l));
        SetTextColor(dc,(id==VERSION_LABEL||id==STATS||id==SECTION_TEXT||id==HELP_TEXT)?MUTED:TEXT);
        SetBkColor(dc,m==WM_CTLCOLOREDIT?PANEL:BG);
        return reinterpret_cast<LRESULT>(m==WM_CTLCOLOREDIT?panelBrush:bgBrush);
    }
    case WM_ERASEBKGND:{
        RECT r{};GetClientRect(h,&r);FillRect(reinterpret_cast<HDC>(w),&r,bgBrush);return 1;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
        if(appIcon)DrawIconEx(dc,18,16,appIcon,32,32,0,nullptr,DI_NORMAL);
        HBRUSH rule=CreateSolidBrush(EDGE);
        RECT top{18,145,396,146},bottom{18,338,396,339};
        FillRect(dc,&top,rule);FillRect(dc,&bottom,rule);DeleteObject(rule);
        EndPaint(h,&ps);return 0;
    }
    case WM_DRAWITEM:drawButton(reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    case WM_TIMER:if(w==STATS_TIMER)updateStats();return 0;
    case TRAY_MESSAGE:if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK||l==WM_RBUTTONUP){restoreWindow();SetForegroundWindow(h);}return 0;
    case WM_COMMAND:case WM_HOTKEY:
        if(modal&&LOWORD(w)!=STOP)return 0;
        switch(LOWORD(w)){
        case TAB_MACRO:setPage(0);break;case TAB_CLICKER:setPage(1);break;case TAB_SETTINGS:setPage(2);break;
        case REC:startRecord();break;case PLAY:play();break;
        case STOP:if(recording)endRecording();if(running){requestStop();message(L"Stopping...");}break;
        case SAVE:fileDialog(true);break;case OPEN:fileDialog(false);break;case CLICK:case CLICK_HK:clicker();break;
        case BUTTON:if(!running&&!recording){mouseButton=mouseButton%3+1;const wchar_t* names[]={L"Left  > ",L"Right  > ",L"Middle  > "};SetWindowTextW(buttonBox,names[mouseButton-1]);}break;
        case APPLY_KEYS:applyKeys();break;
        case LIBRARY:if(!running&&!recording&&!libraryPath.empty())ShellExecuteW(h,L"open",libraryPath.c_str(),nullptr,nullptr,SW_SHOWNORMAL);break;
        case TRAY_BUTTON:minimizeTray();break;
        case TOP:{bool pinned=(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;SetWindowPos(h,pinned?HWND_NOTOPMOST:HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);SetWindowTextW(GetDlgItem(h,TOP),pinned?L"Pin window":L"Unpin window");break;}
        }return 0;
    case FINISHED:
        if(worker.joinable())worker.join();
        updateStats();running=false;KillTimer(window,STATS_TIMER);
        message((std::wstring(failed?L"Input blocked or invalid coordinates":cancel?L"Stopped":L"Completed")+L"  /  "+std::to_wstring(actions.load())+(clickMode?L" clicks":L" events")).c_str());refresh();return 0;
    case WM_CLOSE:
        endRecording();requestStop();if(worker.joinable())worker.join();saveSettings();DestroyWindow(h);return 0;
    case WM_DESTROY:
        if(inTray)Shell_NotifyIconW(NIM_DELETE,&tray);
        unregisterKeys();if(stopEvent)CloseHandle(stopEvent);
        if(font)DeleteObject(font);if(titleFont)DeleteObject(titleFont);if(bgBrush)DeleteObject(bgBrush);if(panelBrush)DeleteObject(panelBrush);
        PostQuitMessage(0);return 0;
    }return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    SetProcessDPIAware();WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;
    wc.lpszClassName=L"AutomatorQuickV211";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    appIcon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,32,32,LR_SHARED));
    smallIcon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,16,16,LR_SHARED));
    wc.hIcon=appIcon?appIcon:LoadIconW(nullptr,IDI_APPLICATION);
    wc.hbrBackground=nullptr;
    if(!RegisterClassW(&wc))return 1;
    RECT rect{0,0,414,400};AdjustWindowRect(&rect,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,FALSE);
    HWND h=CreateWindowW(wc.lpszClassName,L"Automator Quick 2.1.1",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!h)return 1;
    if(smallIcon)SendMessageW(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(smallIcon));
    if(appIcon)SendMessageW(h,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(appIcon));
    HMODULE dwm=LoadLibraryW(L"dwmapi.dll");
    if(dwm){
        using SetAttribute=HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
        auto attr=reinterpret_cast<SetAttribute>(GetProcAddress(dwm,"DwmSetWindowAttribute"));
        BOOL dark=TRUE;if(attr)attr(h,20,&dark,sizeof(dark));FreeLibrary(dwm);
    }
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv&&argc==2){try{macro=load(argv[1]);SetWindowTextW(macroName,std::filesystem::path(argv[1]).filename().c_str());message(L"Macro opened");updateStats();}catch(...){error(L"Cannot open supplied macro.");}}
    if(argv)LocalFree(argv);
    ShowWindow(h,show);MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    return 0;
}
