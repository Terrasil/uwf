#include <uwf/dialog.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shobjidl.h>
#include <memory>
#elif defined(UWF_NATIVE_COCOA)
// Defined by dialog_cocoa.mm.
#endif
#if !defined(UWF_NATIVE_COCOA)
namespace uwf::dialog {
#if defined(_WIN32)
namespace {
struct Wide{wchar_t local[256]{};std::unique_ptr<wchar_t[]> extra;wchar_t* p=local;Status set(std::string_view s)noexcept{if(s.empty())return {};if(s.size()>INT_MAX||s.find('\0')!=std::string_view::npos)return {Error::invalid_argument};int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);if(!n)return {Error::native_failure,GetLastError()};if(n>=256){extra.reset(new(std::nothrow) wchar_t[std::size_t(n)+1]);if(!extra)return {Error::out_of_memory};p=extra.get();}if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),p,n))return {Error::native_failure,GetLastError()};p[n]=0;return {};}};
struct Com {HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);~Com(){if(SUCCEEDED(hr))CoUninitialize();}};
struct Release{void operator()(IUnknown* p)const noexcept{if(p)p->Release();}};
Result<bool> path(IShellItem* item,PathVisitor visitor,void* context)noexcept{PWSTR wide=nullptr;auto hr=item->GetDisplayName(SIGDN_FILESYSPATH,&wide);if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,nullptr,0,nullptr,nullptr);if(!n){auto e=GetLastError();CoTaskMemFree(wide);return std::unexpected(Status{Error::native_failure,e});}char local[1024];std::unique_ptr<char[]> extra;char* p=local;if(n>1024){extra.reset(new(std::nothrow) char[n]);if(!extra){CoTaskMemFree(wide);return std::unexpected(Status{Error::out_of_memory});}p=extra.get();}int done=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,p,n,nullptr,nullptr);CoTaskMemFree(wide);if(!done)return std::unexpected(Status{Error::native_failure,GetLastError()});return visitor(context,{p,static_cast<std::size_t>(n-1)});}
}
#endif
Result<Choice> message(NativeHandle owner,Message m) noexcept {if(m.buttons>Buttons::yes_no_cancel||m.icon>Icon::question||m.text.find('\0')!=std::string_view::npos||m.title.find('\0')!=std::string_view::npos)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
    if(owner.backend!=Backend::win32)return std::unexpected(Status{Error::unsupported});Wide title,text;if(auto s=title.set(m.title);!s)return std::unexpected(s);if(auto s=text.set(m.text);!s)return std::unexpected(s);constexpr UINT buttons[]={MB_OK,MB_OKCANCEL,MB_YESNO,MB_YESNOCANCEL};constexpr UINT icons[]={0,MB_ICONINFORMATION,MB_ICONWARNING,MB_ICONERROR,MB_ICONQUESTION};int c=MessageBoxW(reinterpret_cast<HWND>(owner.window),text.p,title.p,buttons[unsigned(m.buttons)]|icons[unsigned(m.icon)]);switch(c){case IDOK:return Choice::ok;case IDCANCEL:return Choice::cancel;case IDYES:return Choice::yes;case IDNO:return Choice::no;default:return std::unexpected(Status{Error::native_failure,GetLastError()});}
#else
    (void)owner;return std::unexpected(Status{Error::unsupported});
#endif
}
Result<bool> file(NativeHandle owner,FileOptions options,PathVisitor visitor,void* context) noexcept {if(!visitor||options.mode>FileMode::directory||(options.multiple&&options.mode==FileMode::save)||options.title.find('\0')!=std::string_view::npos)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
    if(owner.backend!=Backend::win32)return std::unexpected(Status{Error::unsupported});Com com;if(FAILED(com.hr))return std::unexpected(Status{Error::native_failure,com.hr});IFileDialog* raw=nullptr;HRESULT hr=CoCreateInstance(options.mode==FileMode::save?CLSID_FileSaveDialog:CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_IFileDialog,reinterpret_cast<void**>(&raw));if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});std::unique_ptr<IFileDialog,Release> dlg(raw);FILEOPENDIALOGOPTIONS flags{};if(FAILED(hr=dlg->GetOptions(&flags)))return std::unexpected(Status{Error::native_failure,hr});flags|=FOS_FORCEFILESYSTEM|FOS_NOCHANGEDIR;if(options.mode==FileMode::directory)flags|=FOS_PICKFOLDERS;if(options.multiple)flags|=FOS_ALLOWMULTISELECT;if(FAILED(hr=dlg->SetOptions(flags)))return std::unexpected(Status{Error::native_failure,hr});Wide title;if(auto s=title.set(options.title);!s)return std::unexpected(s);if(!options.title.empty()&&FAILED(hr=dlg->SetTitle(title.p)))return std::unexpected(Status{Error::native_failure,hr});hr=dlg->Show(reinterpret_cast<HWND>(owner.window));if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return false;if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});
    if(options.multiple){IFileOpenDialog* op=nullptr;if(FAILED(hr=dlg->QueryInterface(IID_IFileOpenDialog,reinterpret_cast<void**>(&op))))return std::unexpected(Status{Error::native_failure,hr});std::unique_ptr<IFileOpenDialog,Release> open(op);IShellItemArray* items=nullptr;if(FAILED(hr=open->GetResults(&items)))return std::unexpected(Status{Error::native_failure,hr});std::unique_ptr<IShellItemArray,Release> array(items);DWORD n=0;if(FAILED(hr=array->GetCount(&n)))return std::unexpected(Status{Error::native_failure,hr});for(DWORD k=0;k<n;++k){IShellItem* item=nullptr;if(FAILED(hr=array->GetItemAt(k,&item)))return std::unexpected(Status{Error::native_failure,hr});std::unique_ptr<IShellItem,Release> i(item);auto s=path(item,visitor,context);if(!s)return std::unexpected(s.error());if(!*s)break;}}
    else{IShellItem* item=nullptr;if(FAILED(hr=dlg->GetResult(&item)))return std::unexpected(Status{Error::native_failure,hr});std::unique_ptr<IShellItem,Release> i(item);auto s=path(item,visitor,context);if(!s)return std::unexpected(s.error());}return true;
#else
    (void)owner;(void)context;return std::unexpected(Status{Error::unsupported});
#endif
}
}
#endif
