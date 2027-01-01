// Windows: DAW の代わりの窓にプラグインの画面を付け、.mid を落とす・引き出すの両方を確かめる。左端の帯が DAW 役
#include "../platform/dnd_win.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/gui/iplugview.h"
using namespace Steinberg; using namespace Steinberg::Vst;
void st::Files::cOpen(void*){} void st::Files::cSave(void*,const char*,const char*,const unsigned char*,int){}
static std::wstring mid; static HWND top;
struct Tgt:st::DropIn{Tgt():DropIn(nullptr){} HRESULT STDMETHODCALLTYPE Drop(IDataObject*d,DWORD,POINTL,DWORD*e)override{FORMATETC f=st::DragData::fmt();STGMEDIUM m;*e=DROPEFFECT_NONE;if(d->GetData(&f,&m)!=S_OK)return S_OK;wchar_t p[2048]=L"";DragQueryFileW((HDROP)m.hGlobal,0,p,2048);ReleaseStgMedium(&m);std::vector<unsigned char>v;bool ok=st::readAll(st::utf8(p),v);printf("got %s ok %d size %d head %.4s\n",st::utf8(p).c_str(),ok,(int)v.size(),v.size()>4?(char*)v.data():"");fflush(stdout);*e=DROPEFFECT_COPY;return S_OK;}};
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_LBUTTONDOWN){st::DragData*o=new st::DragData(mid);st::DragSrc*s=new st::DragSrc;DWORD e=0;HRESULT r=DoDragDrop(o,s,DROPEFFECT_COPY,&e);printf("drop in result %lx effect %lu\n",r,e);fflush(stdout);return 0;}return DefWindowProcW(h,m,w,l);}
int main(int,char**a){SetProcessDPIAware();OleInitialize(nullptr);mid=st::wide(a[2]);std::string er;auto m=VST3::Hosting::Module::create(a[1],er);if(!m){puts(er.c_str());return 1;}auto f=m->getFactory();HostApplication app;auto c=f.createInstance<IComponent>(f.classInfos()[0].ID());c->initialize(&app);FUnknownPtr<IEditController>ec(c);
 WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"daw";wc.hbrBackground=(HBRUSH)GetStockObject(GRAY_BRUSH);RegisterClassW(&wc);top=CreateWindowExW(0,L"daw",L"daw",WS_POPUP|WS_VISIBLE,0,0,1300,600,nullptr,nullptr,wc.hInstance,nullptr);HWND box=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE,200,0,1100,580,top,nullptr,wc.hInstance,nullptr);
 RegisterDragDrop(top,new Tgt);IPlugView*v=ec->createView("editor");printf("attach %d\n",(int)v->attached(box,"HWND"));fflush(stdout);MSG g;DWORD t0=GetTickCount();while(GetTickCount()-t0<(DWORD)atoi(a[3])){while(PeekMessageW(&g,nullptr,0,0,PM_REMOVE)){TranslateMessage(&g);DispatchMessageW(&g);}Sleep(5);}v->removed();v->release();ec=nullptr;c->terminate();puts("closed");return 0;}
