#pragma once
// Native Win32 reconstruction of Template v0.1.34's two-pane theme editor.
// Shared colour surface for the modeless theme and individual preset editors.
#include "EditorCore/Themes.hpp"
#include "WindowsVoiceGrid.hpp"
#include "WindowsThemeFiles.hpp"
#include "WindowsThemeReset.hpp"
#include "WindowsPresetColours.hpp"
#include "WindowsModule.hpp"
#include "WindowsPrompt.hpp"
#include "EditorCore/Trash.hpp"
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include <optional>

namespace oxo {
class ThemeEditorWindow {
public:
    struct Host {
        std::function<themes::Palette()> theme;
        std::function<std::string()> activeFile;
        std::function<void(const themes::Palette&,const std::string&)> apply;
        std::function<void(const themes::Palette&)> edit;
        std::function<winvoice::Palette()> voice;
        std::function<void(const winvoice::Palette&)> setVoice;
        std::function<bool()> presetTextColours;
        std::function<void(bool)> setPresetTextColours;
        std::function<std::vector<winthemefiles::Entry>()> userThemes;
        std::function<std::filesystem::path()> themeFolder;
        std::function<bool()> saveDefault;
        std::function<wintheme::ResetSnapshot()> resetBaseline;
    };
    ThemeEditorWindow()=default;
    ThemeEditorWindow(const ThemeEditorWindow&)=delete;
    ThemeEditorWindow& operator=(const ThemeEditorWindow&)=delete;
    ~ThemeEditorWindow(){Close();}
    void Show(HWND owner,Host host) {
        if(hwnd_ && preset_)Close();
        host_=std::move(host);preset_=false;associated_=host_.activeFile();
        if(hwnd_) {Refresh();ShowWindow(hwnd_,SW_SHOWNORMAL);SetForegroundWindow(hwnd_);return;}
        Open(owner,L"Synth2+ - Theme Editor");
    }
    // Modeless, but no edits reach the preset until the user clicks OK.
    void ShowPreset(HWND owner,std::wstring title,uint32_t initial,uint32_t fallback,
                    std::function<bool(uint32_t)> commit) {
        Close();preset_=true;presetTitle_=std::move(title);presetValue_=initial;
        presetDefault_=fallback;commit_=std::move(commit);
        Open(owner,L"Synth2+ - Set Preset Colour");
    }
    void Close(){if(hwnd_)DestroyWindow(hwnd_);}
    void Refresh(){if(!hwnd_ || preset_)return;associated_=host_.activeFile();Populate();}
private:
    static constexpr int kRows=themes::kSlotCount+winvoice::ExtraCount;
    enum { kList=100,kHex,kReset,kResetAll,kDefault,kLoad,kSave,kSaveAs,kClose,kDelete,kPresetColours,kOK,kCancel,kRed,kGreen,kBlue };
    static constexpr DWORD kStyle=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
    static constexpr uint32_t kPanel=0x292A2D,kInset=0x18191C,kBorder=0x505159,kInk=0xEEEEEE,kMuted=0xB7B8BC,kAccent=0xD0A05A;
    static constexpr const wchar_t* kNames[]={L"Main Panel",L"Section Headers",L"Section Header Text",L"Parameter Labels",L"Knob Body",L"Knob Gradient",L"Knob Dial",L"Buttons",L"Button LEDs",L"Radio LEDs",L"Display Text",L"Display Gradient Top",L"Display Gradient Bottom"};
    static COLORREF RGBRef(uint32_t c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
    static void Fill(HDC dc,RECT r,uint32_t c){HBRUSH b=CreateSolidBrush(RGBRef(c));FillRect(dc,&r,b);DeleteObject(b);}
    static void Border(HDC dc,RECT r,uint32_t c){HBRUSH b=CreateSolidBrush(RGBRef(c));FrameRect(dc,&r,b);DeleteObject(b);}
    static void Label(HDC dc,const std::wstring& s,RECT r,uint32_t colour,bool centered=false){
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGBRef(colour));
        DrawTextW(dc,s.c_str(),int(s.size()),&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|(centered?DT_CENTER:DT_LEFT)|DT_NOPREFIX);
    }
    static std::wstring Wide(const std::string& utf8){
        if(utf8.empty())return {};
        const int n=MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),nullptr,0);
        if(n<=0)return {};std::wstring s(size_t(n),L'\0');
        MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),s.data(),n);return s;
    }
    static std::string Utf8(const std::wstring& wide){
        if(wide.empty())return {};
        const int n=WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),nullptr,0,nullptr,nullptr);
        if(n<=0)return {};std::string s(size_t(n),'\0');
        WideCharToMultiByte(CP_UTF8,0,wide.data(),int(wide.size()),s.data(),n,nullptr,nullptr);return s;
    }
    static std::wstring Text(HWND h){std::wstring s(size_t(GetWindowTextLengthW(h))+1,L'\0');s.resize(size_t(GetWindowTextW(h,s.data(),int(s.size()))));return s;}
    static win::WindowClass& Class(){static win::WindowClass c(L"Sl23Synth2PlusComponentThemeEditor",&Proc);return c;}
    void Open(HWND owner,const wchar_t* title){
        if(!Class().Acquire())return;
        registered_=true;
        RECT r{0,0,preset_?344:590,preset_?350:420};AdjustWindowRectEx(&r,kStyle,FALSE,WS_EX_TOOLWINDOW);
        RECT anchor{};GetWindowRect(owner,&anchor);
        const int w=r.right-r.left,h=r.bottom-r.top;
        int x=(anchor.left+anchor.right-w)/2,y=(anchor.top+anchor.bottom-h)/2;
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if(GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor)){
            x=std::max(int(monitor.rcWork.left),std::min(x,int(monitor.rcWork.right)-w));
            y=std::max(int(monitor.rcWork.top),std::min(y,int(monitor.rcWork.bottom)-h));
        }
        hwnd_=CreateWindowExW(WS_EX_TOOLWINDOW,Class().Name(),title,kStyle,x,y,w,h,
                    owner?GetAncestor(owner,GA_ROOT):nullptr,nullptr,win::ModuleInstance(),this);
        if(!hwnd_){if(registered_){Class().Release();registered_=false;}return;}
        ShowWindow(hwnd_,SW_SHOWNORMAL);UpdateWindow(hwnd_);
    }
    HWND Make(const wchar_t* cls,const wchar_t* caption,DWORD style,int x,int y,int w,int h,int id){
        HWND c=CreateWindowExW(0,cls,caption,WS_CHILD|WS_VISIBLE|style,x,y,w,h,hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),win::ModuleInstance(),nullptr);
        if(c)SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font_),TRUE);return c;
    }
    void Button(const wchar_t* caption,int x,int y,int w,int h,int id){Make(L"BUTTON",caption,BS_OWNERDRAW|WS_TABSTOP,x,y,w,h,id);}
    int Left() const{return preset_?8:254;}
    int Top() const{return preset_?30:74;}
    int Selected() const {return selected_;}
    uint32_t Slot(int i) const{return i<themes::kSlotCount?host_.theme()[size_t(i)]:host_.voice()[size_t(i-themes::kSlotCount)];}
    uint32_t Current() const{return preset_?(presetValue_==winpresetcolour::kDefault?presetDefault_:presetValue_):Slot(Selected());}
    const wchar_t* Name(int i) const{return i<themes::kSlotCount?kNames[i]:winvoice::Labels[size_t(i-themes::kSlotCount)];}
    static uint32_t Hsv(float h,float s,float v){
        h-=std::floor(h);const float f=h*6;const int i=int(f);const float k=f-i,p=v*(1-s),q=v*(1-k*s),t=v*(1-(1-k)*s);
        const float a[6][3]={{v,t,p},{q,v,p},{p,v,t},{p,q,v},{t,p,v},{v,p,q}};
        const auto& c=a[i%6];return (uint32_t(std::lround(c[0]*255))<<16)|(uint32_t(std::lround(c[1]*255))<<8)|uint32_t(std::lround(c[2]*255));
    }
    void SyncHsv(){
        const auto c=Current();const float r=float((c>>16)&255)/255,g=float((c>>8)&255)/255,b=float(c&255)/255;
        val_=std::max({r,g,b});const float lo=std::min({r,g,b}),d=val_-lo;
        sat_=val_>0?d/val_:0;
        if(d>0){hue_=(val_==r?(g-b)/d:val_==g?2+(b-r)/d:4+(r-g)/d)/6;hue_-=std::floor(hue_);}
    }
    void UpdateFields(bool updateHex,int editing=-1){
        populating_=true;
        if(updateHex)SetWindowTextW(hex_,Wide(themes::Hex(Current())).c_str());
        for(int i=0;i<3;++i)if(i!=editing && channel_[size_t(i)]) {
            const auto value=std::to_wstring((Current()>>((2-i)*8))&255);
            if(Text(channel_[size_t(i)])!=value)SetWindowTextW(channel_[size_t(i)],value.c_str());
        }
        populating_=false;
    }
    void Populate(){
        SyncHsv();UpdateFields(true);
        if(list_)InvalidateRect(list_,nullptr,FALSE);
        if(check_)InvalidateRect(check_,nullptr,FALSE);
        InvalidateRect(hwnd_,nullptr,FALSE);
    }
    void Change(uint32_t c,bool updateHex=true,bool syncHsv=true,int editing=-1){
        if(preset_)presetValue_=c;
        else if(Selected()<themes::kSlotCount){auto p=host_.theme();p[size_t(Selected())]=c;host_.edit(p);}
        else {auto p=host_.voice();p[size_t(Selected()-themes::kSlotCount)]=c;host_.setVoice(p);}
        if(syncHsv)SyncHsv();
        UpdateFields(updateHex,editing);
        if(list_)InvalidateRect(list_,nullptr,FALSE);InvalidateRect(hwnd_,nullptr,FALSE);
    }
    void CreateControls(){
        font_=CreateFontW(-13,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        bg_=CreateSolidBrush(RGBRef(kInset));panel_=CreateSolidBrush(RGBRef(kPanel));
        if(!preset_){
            list_=Make(L"LISTBOX",L"",LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_TABSTOP,12,51,224,308,kList);
            SendMessageW(list_,LB_SETITEMHEIGHT,0,26);
            for(int i=0;i<kRows;++i)SendMessageW(list_,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(Name(i)));
            selected_=0;SendMessageW(list_,LB_SETCURSEL,0,0);
            check_=Make(L"BUTTON",L"Use individual preset colours",BS_OWNERDRAW|WS_TABSTOP,12,364,224,23,kPresetColours);
            Button(L"Delete theme",12,389,106,23,kDelete);
            Button(L"Reset colour",258,348,100,27,kReset);Button(L"Reset all",364,348,86,27,kResetAll);Button(L"Save Default",456,348,118,27,kDefault);
            Button(L"Load",258,381,74,27,kLoad);Button(L"Save",338,381,74,27,kSave);Button(L"Save As",418,381,76,27,kSaveAs);Button(L"Close",500,381,74,27,kClose);
        }else{
            Button(L"Reset",12,312,100,27,kReset);Button(L"Cancel",118,312,100,27,kCancel);Button(L"OK",224,312,108,27,kOK);
        }
        hex_=Make(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,Left()+220,Top()+4,100,23,kHex);
        SendMessageW(hex_,EM_SETLIMITTEXT,7,0);
        for(int i=0;i<3;++i){channel_[size_t(i)]=Make(L"EDIT",L"",WS_BORDER|ES_NUMBER|ES_CENTER|WS_TABSTOP,Left()+277,Top()+170+i*29,43,23,kRed+i);
            SendMessageW(channel_[size_t(i)],EM_SETLIMITTEXT,3,0);}
        Populate();
    }
    void PaintPicker(HDC dc){
        const int x=Left(),y=Top();const auto c=Current();
        Fill(dc,{x,y,x+324,y+264},kPanel);
        Fill(dc,{x+4,y+4,x+214,y+27},c);Border(dc,{x+4,y+4,x+214,y+27},kBorder);
        // A 288 x 126 saturation/value area, with a separate hue strip.
        constexpr int w=286,h=126;std::vector<uint32_t> pixels(size_t(w)*h);
        for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx)pixels[size_t(yy)*w+xx]=Hsv(hue_,float(xx)/(w-1),1-float(yy)/(h-1));
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        StretchDIBits(dc,x+4,y+34,w,h,0,0,w,h,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        for(int yy=0;yy<h;++yy)Fill(dc,{x+298,y+34+yy,x+320,y+35+yy},Hsv(float(yy)/(h-1),1,1));
        const int sx=x+4+int(std::lround(sat_*(w-1))),sy=y+34+int(std::lround((1-val_)*(h-1)));
        const int hy=y+34+int(std::lround(hue_*(h-1)));
        Border(dc,{sx-5,sy-5,sx+6,sy+6},0x000000);Border(dc,{sx-4,sy-4,sx+5,sy+5},0xFFFFFF);
        Border(dc,{x+296,hy-2,x+322,hy+3},0xFFFFFF);
        for(int i=0;i<3;++i){
            const int yy=y+170+i*29,shift=(2-i)*8;
            const int value=int((c>>shift)&255);const wchar_t* labels[]={L"Red:",L"Green:",L"Blue:"};
            Label(dc,labels[i],{x+4,yy,x+62,yy+23},kInk);
            Fill(dc,{x+65,yy+8,x+268,yy+15},kInset);
            Fill(dc,{x+65,yy+8,x+65+value*203/255,yy+15},kAccent);
            const int mx=x+65+value*203/255;Fill(dc,{mx-3,yy+3,mx+4,yy+20},kInk);
            Fill(dc,{x+277,yy,x+320,yy+23},kInset);Border(dc,{x+277,yy,x+320,yy+23},kBorder);
            Label(dc,std::to_wstring(value),{x+277,yy,x+320,yy+23},kInk,true);
        }
        if(preset_ && presetValue_==winpresetcolour::kDefault)Label(dc,L"Theme default",{x+4,y+4,x+214,y+27},0x777777,true);
    }
    void Paint(){
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd_,&ps);RECT client{};GetClientRect(hwnd_,&client);
        HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,client.right,client.bottom);HGDIOBJ old=SelectObject(mem,bmp);HGDIOBJ oldFont=SelectObject(mem,font_);
        Fill(mem,client,kPanel);Border(mem,client,kBorder);
        if(!preset_){Label(mem,L"THEME EDITOR",{12,4,236,29},kInk);Label(mem,L"COMPONENTS",{12,34,236,50},kMuted);Border(mem,{246,30,586,416},kBorder);Label(mem,Name(Selected()),{258,34,574,64},kInk);}
        else Label(mem,presetTitle_,{12,4,332,28},kInk);
        PaintPicker(mem);BitBlt(dc,0,0,client.right,client.bottom,mem,0,0,SRCCOPY);
        SelectObject(mem,oldFont);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(hwnd_,&ps);
    }
    void DrawItem(const DRAWITEMSTRUCT& item){
        if(item.CtlID==kList){
            if(item.itemID==UINT(-1)||item.itemID>=UINT(kRows))return;
            Fill(item.hDC,item.rcItem,(item.itemState&ODS_SELECTED)?0x42382B:kInset);
            auto r=item.rcItem;RECT sw{r.left+5,r.top+5,r.left+21,r.top+21};Fill(item.hDC,sw,Slot(int(item.itemID)));Border(item.hDC,sw,kBorder);
            r.left+=27;Label(item.hDC,Name(int(item.itemID)),r,kInk);
        }else if(item.CtlID==kPresetColours){
            Fill(item.hDC,item.rcItem,kPanel);
            auto r=item.rcItem;const int cy=(r.top+r.bottom)/2;
            RECT box{r.left+1,cy-7,r.left+15,cy+7};
            const bool checked=host_.presetTextColours();
            Fill(item.hDC,box,checked?kAccent:kInset);Border(item.hDC,box,kBorder);
            if(checked){HPEN pen=CreatePen(PS_SOLID,2,RGBRef(kInset));auto old=SelectObject(item.hDC,pen);
                MoveToEx(item.hDC,box.left+3,cy,nullptr);LineTo(item.hDC,box.left+6,cy+3);LineTo(item.hDC,box.right-3,cy-4);SelectObject(item.hDC,old);DeleteObject(pen);}
            r.left+=20;Label(item.hDC,Text(item.hwndItem),r,kInk);
        }else if(item.CtlType==ODT_BUTTON){
            Fill(item.hDC,item.rcItem,(item.itemState&ODS_SELECTED)?0x4A4C50:kInset);Border(item.hDC,item.rcItem,kBorder);
            Label(item.hDC,Text(item.hwndItem),item.rcItem,kInk,true);
        }
        if(item.itemState&ODS_FOCUS){auto r=item.rcItem;InflateRect(&r,-2,-2);DrawFocusRect(item.hDC,&r);}
    }
    void Pointer(int x,int y,bool begin){
        x-=Left();y-=Top();
        if(begin){drag_=0;if(y>=34 && y<160){if(x>=4 && x<290)drag_=1;else if(x>=298 && x<320)drag_=2;}
            for(int i=0;i<3;++i)if(y>=170+i*29 && y<193+i*29 && x>=62 && x<=272)drag_=3+i;
            if(drag_)SetCapture(hwnd_);}
        if(drag_==1){sat_=std::clamp(float(x-4)/285,0.f,1.f);val_=1-std::clamp(float(y-34)/125,0.f,1.f);Change(Hsv(hue_,sat_,val_),true,false);}
        else if(drag_==2){hue_=std::clamp(float(y-34)/125,0.f,0.999999f);Change(Hsv(hue_,sat_,val_),true,false);}
        else if(drag_>=3){const int shift=(5-drag_)*8;const uint32_t n=uint32_t(std::lround(std::clamp(float(x-65)/203,0.f,1.f)*255));Change((Current()&~(255u<<shift))|(n<<shift));}
    }
    std::vector<themes::Named> Entries() const{auto out=themes::Factory();for(auto& e:host_.userThemes())out.push_back(e.theme);return out;}
    void Load(){
        const auto entries=Entries();HMENU m=CreatePopupMenu();if(!m)return;
        const size_t factory=themes::Factory().size();
        int active=-1;
        for(size_t i=0;i<entries.size();++i)if(entries[i].palette==host_.theme() &&
            (i<factory?associated_.empty():winthemefiles::SameName(entries[i].name,associated_))){active=int(i);break;}
        winthemefiles::AppendChoices(m,entries,1,active);
        RECT r{};GetWindowRect(GetDlgItem(hwnd_,kLoad),&r);const int choice=int(TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,hwnd_,nullptr));DestroyMenu(m);
        if(choice>0&&choice<=int(entries.size())){const auto& e=entries[size_t(choice-1)];host_.apply(e.palette,size_t(choice-1)>=factory?e.name:std::string{});associated_=host_.activeFile();Populate();}
    }
    void SaveTo(const std::string& key,bool requireExisting){
        bool ambiguous=false;
        const auto existing=winthemefiles::ExistingFile(host_.themeFolder(),key,ambiguous);
        if(ambiguous || (requireExisting && existing.empty())){
            MessageBoxW(hwnd_,L"The selected theme or folder is no longer available, or its name is ambiguous.",L"Themes",MB_OK|MB_ICONWARNING);return;
        }
        if(!existing.empty()){
            const auto question=L"Replace the theme '"+Wide(key)+L"'? A backup will be retained.";
            if(MessageBoxW(hwnd_,question.c_str(),L"Save theme",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
        }
        if(!winthemefiles::Save(host_.themeFolder(),key,host_.theme(),host_.voice())){
            MessageBoxW(hwnd_,L"Unable to save theme.",L"Themes",MB_OK|MB_ICONWARNING);return;
        }
        host_.apply(host_.theme(),key);associated_=key;Populate();
    }
    void NewTheme(){
        const auto root=host_.themeFolder();
        std::error_code ec;std::filesystem::create_directories(root,ec);
        if(ec){MessageBoxW(hwnd_,L"Unable to open the Themes folder.",L"Themes",MB_OK|MB_ICONWARNING);return;}
        const auto initial=std::filesystem::absolute(root,ec).wstring();
        if(ec){MessageBoxW(hwnd_,L"Unable to open the Themes folder.",L"Themes",MB_OK|MB_ICONWARNING);return;}
        wchar_t filename[4096]={};
        OPENFILENAMEW dialog{};
        dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=hwnd_;
        dialog.lpstrFile=filename;dialog.nMaxFile=4096;
        dialog.lpstrInitialDir=initial.c_str();dialog.lpstrTitle=L"Save theme";
        dialog.lpstrFilter=L"Synth2+ themes (*.json)\0*.json\0";
        dialog.lpstrDefExt=L"json";
        // Overwrite confirmation is handled in SaveTo, using the full theme key.
        dialog.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
        if(!GetSaveFileNameW(&dialog))return;
        const auto key=winthemefiles::KeyForSavePath(root,std::filesystem::path(filename));
        if(key.empty()){
            MessageBoxW(hwnd_,L"Choose a valid .json theme name inside the Themes folder.",L"Themes",MB_OK|MB_ICONWARNING);return;
        }
        SaveTo(key,false);
    }
    void Save(bool as){
        if(as){NewTheme();return;}
        const auto entries=Entries();const size_t factory=themes::Factory().size();
        HMENU menu=CreatePopupMenu();if(!menu)return;
        constexpr UINT newTheme=20000; // outside the theme command range (max 10000 files)
        AppendMenuW(menu,MF_STRING,newTheme,L"New Theme");
        if(entries.size()>factory){
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            // Same nested user tree as Load; built-in factory themes cannot be overwritten.
            int active=-1;
            for(size_t i=factory;i<entries.size();++i)if(winthemefiles::SameName(entries[i].name,associated_)){active=int(i);break;}
            winthemefiles::AppendUserTree(menu,winthemefiles::UserTree(entries,factory),entries,1,active,true);
        }
        RECT r{};GetWindowRect(GetDlgItem(hwnd_,kSave),&r);
        const int choice=int(TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,hwnd_,nullptr));DestroyMenu(menu);
        if(choice==int(newTheme)){NewTheme();return;}
        if(choice>0 && size_t(choice-1)>=factory && size_t(choice-1)<entries.size())SaveTo(entries[size_t(choice-1)].name,true);
    }
    void Command(int id,int code){
        if(id==kHex&&code==EN_CHANGE&&!populating_){uint32_t c=0;if(themes::ParseHex(Utf8(Text(hex_)),c))Change(c,false);return;}
        if(id>=kRed&&id<=kBlue && !populating_){
            const int i=id-kRed;const auto text=Text(channel_[size_t(i)]);
            if(code==EN_CHANGE && !text.empty()){
                unsigned n=0;bool valid=true;for(wchar_t c:text){if(c<L'0'||c>L'9'){valid=false;break;}n=n*10+unsigned(c-L'0');}
                if(valid&&n<=255){const int shift=(2-i)*8;Change((Current()&~(255u<<shift))|(n<<shift),true,true,i);}
            }else if(code==EN_KILLFOCUS)UpdateFields(true);
            return;
        }
        if(id==kList&&code==LBN_SELCHANGE){const int i=int(SendMessageW(list_,LB_GETCURSEL,0,0));if(i>=0&&i<kRows){selected_=i;Populate();}return;}
        if(code!=BN_CLICKED)return;
        if(id==kClose||id==kCancel){Close();return;}
        if(preset_){if(id==kReset){presetValue_=winpresetcolour::kDefault;Populate();}else if(id==kOK&&commit_&&commit_(presetValue_))Close();return;}
        switch(id){
        case kReset:Change(host_.resetBaseline().Colour(Selected()));break;
        case kResetAll:{
            const auto saved=host_.resetBaseline();
            host_.edit(saved.standard);host_.setVoice(saved.extra);Populate();break;
        }
        case kDefault:if(host_.saveDefault&&!host_.saveDefault())MessageBoxW(hwnd_,L"Unable to save default theme.",L"Themes",MB_OK|MB_ICONWARNING);break;
        case kLoad:Load();break;case kSave:Save(false);break;case kSaveAs:Save(true);break;
        case kDelete:{
            if(associated_.empty()){MessageBoxW(hwnd_,L"Select a saved user theme first.",L"Themes",MB_OK|MB_ICONINFORMATION);break;}
            bool ambiguous=false;const auto file=winthemefiles::ExistingFile(host_.themeFolder(),associated_,ambiguous);
            std::error_code ec;
            if(ambiguous||file.empty()||std::filesystem::is_symlink(file,ec)||ec||!std::filesystem::is_regular_file(file,ec)||ec){MessageBoxW(hwnd_,L"No writable user theme file was found.",L"Themes",MB_OK|MB_ICONWARNING);break;}
            const auto question=L"Move the theme '"+Wide(associated_)+L"' to the Recycle Bin?";
            if(MessageBoxW(hwnd_,question.c_str(),L"Delete theme",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)break;
            if(oxo::MoveToTrash(file)){host_.edit(host_.theme());associated_.clear();Populate();}
            else MessageBoxW(hwnd_,L"Unable to move this theme to the Recycle Bin. No permanent deletion was requested.",L"Themes",MB_OK|MB_ICONWARNING);
            break;}
        case kPresetColours:host_.setPresetTextColours(!host_.presetTextColours());InvalidateRect(check_,nullptr,FALSE);break;
        default:break;
        }
    }
    LRESULT Message(UINT msg,WPARAM wp,LPARAM lp){
        switch(msg){
        case WM_CREATE:CreateControls();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:Paint();return 0;
        case WM_MEASUREITEM:{auto* m=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);if(m&&m->CtlID==kList){m->itemHeight=26;return TRUE;}break;}
        case WM_DRAWITEM:if(lp){DrawItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}break;
        case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{HDC dc=reinterpret_cast<HDC>(wp);const bool isPanel=msg==WM_CTLCOLORSTATIC||msg==WM_CTLCOLORBTN;SetTextColor(dc,RGBRef(kInk));SetBkColor(dc,RGBRef(isPanel?kPanel:kInset));return reinterpret_cast<LRESULT>(isPanel?panel_:bg_);}
        case WM_CONTEXTMENU:if(!preset_ && reinterpret_cast<HWND>(wp)==list_){
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};int row=selected_;
            if(pt.x!=-1 || pt.y!=-1){POINT local=pt;ScreenToClient(list_,&local);const auto hit=SendMessageW(list_,LB_ITEMFROMPOINT,0,MAKELPARAM(local.x,local.y));
                if(HIWORD(hit))return 0;row=int(LOWORD(hit));}else{RECT r{};GetWindowRect(list_,&r);pt={r.left+12,r.top+12};}
            if(row<0||row>=kRows)return 0;selected_=row;SendMessageW(list_,LB_SETCURSEL,row,0);Populate();
            HMENU m=CreatePopupMenu();if(!m)return 0;AppendMenuW(m,MF_STRING,1,L"Copy");AppendMenuW(m,MF_STRING|(copied_?0:MF_GRAYED),2,L"Paste");
            const int choice=int(TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,hwnd_,nullptr));DestroyMenu(m);
            if(choice==1)copied_=Current();else if(choice==2&&copied_)Change(*copied_);return 0;
        }break;
        case WM_COMMAND:Command(LOWORD(wp),HIWORD(wp));return 0;
        case WM_LBUTTONDOWN:Pointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),true);return 0;
        case WM_MOUSEMOVE:if(drag_)Pointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),false);return 0;
        case WM_LBUTTONUP:if(drag_){Pointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),false);drag_=0;ReleaseCapture();}return 0;
        case WM_CAPTURECHANGED:drag_=0;return 0;
        case WM_CLOSE:Close();return 0;
        case WM_NCDESTROY:{const HWND h=hwnd_;hwnd_=list_=hex_=check_=nullptr;channel_.fill(nullptr);const auto result=DefWindowProcW(h,msg,wp,lp);if(font_)DeleteObject(font_);if(bg_)DeleteObject(bg_);if(panel_)DeleteObject(panel_);font_=nullptr;bg_=panel_=nullptr;commit_={};if(registered_){Class().Release();registered_=false;}return result;}
        }
        return DefWindowProcW(hwnd_,msg,wp,lp);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto* self=reinterpret_cast<ThemeEditorWindow*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCCREATE){self=static_cast<ThemeEditorWindow*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);if(!self)return FALSE;self->hwnd_=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));return TRUE;}
        return self?self->Message(m,w,l):DefWindowProcW(h,m,w,l);
    }
    Host host_;HWND hwnd_=nullptr,list_=nullptr,hex_=nullptr,check_=nullptr;HFONT font_=nullptr;HBRUSH bg_=nullptr,panel_=nullptr;
    bool registered_=false,preset_=false,populating_=false;int selected_=0,drag_=0;float hue_=0,sat_=0,val_=0;
    std::string associated_;std::wstring presetTitle_;uint32_t presetValue_=winpresetcolour::kDefault,presetDefault_=0xE0FFFF;
    std::array<HWND,3> channel_{};std::optional<uint32_t> copied_;
    std::function<bool(uint32_t)> commit_;
};
} // namespace oxo
