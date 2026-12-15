#include <tpl/tpl.hpp>
#include <algorithm>
#include <optional>
#include <array>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
#include <utility>

// Portable demonstration: formatting and application policy only.
// Native enumeration and all platform operations are implemented by tpl.
namespace {
using namespace tpl;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
void report(const char* operation, Status s) noexcept {
    if (!s) std::printf("[status] %s: code=%u native=%lld%s\n", operation,
        unsigned(s.code), static_cast<long long>(s.native),
        s.code == Error::unsupported ? " (unsupported by this backend)" : "");
}
void result(const char* operation, Status s) noexcept {
    if (s) std::printf("[ok] %s\n", operation); else report(operation,s);
}
const char* backend_name(Backend b) {
    switch(b) {
    case Backend::win32:return "Win32"; case Backend::xcb:return "XCB";
    case Backend::wayland:return "Wayland"; case Backend::cocoa:return "Cocoa";
    case Backend::android:return "Android"; case Backend::uikit:return "UIKit";
    case Backend::headless:return "Headless"; default:return "Automatic";
    }
}
const char* event_name(EventType e) {
#define TPL_EVENT(x) case EventType::x:return #x
    switch(e) {
    TPL_EVENT(close_requested); TPL_EVENT(resized); TPL_EVENT(moved);
    TPL_EVENT(focus_gained); TPL_EVENT(focus_lost); TPL_EVENT(key_down); TPL_EVENT(key_up);
    TPL_EVENT(mouse_move); TPL_EVENT(mouse_down); TPL_EVENT(mouse_up); TPL_EVENT(scroll);
    TPL_EVENT(raw_mouse); TPL_EVENT(text); TPL_EVENT(minimized); TPL_EVENT(maximized);
    TPL_EVENT(restored); TPL_EVENT(pixel_resized); TPL_EVENT(surface_lost);
    TPL_EVENT(surface_available); TPL_EVENT(shown); TPL_EVENT(hidden); TPL_EVENT(fullscreen_changed);
    TPL_EVENT(exposed); TPL_EVENT(mouse_enter); TPL_EVENT(mouse_leave); TPL_EVENT(dpi_changed);
    TPL_EVENT(display_changed); TPL_EVENT(touch_down); TPL_EVENT(touch_up); TPL_EVENT(touch_move);
    TPL_EVENT(pen_down); TPL_EVENT(pen_up); TPL_EVENT(pen_move); TPL_EVENT(device_changed);
    TPL_EVENT(clipboard_changed); TPL_EVENT(touch_cancel); TPL_EVENT(pen_cancel);
    }
#undef TPL_EVENT
    return "unknown_event";
}
const char* key_name(Key k) {
    static constexpr const char* letters[]={"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z"};
    static constexpr const char* digits[]={"1","2","3","4","5","6","7","8","9","0"};
    static constexpr const char* functions[]={"F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12"};
    auto n=unsigned(k);
    if(n>=4&&n<=29)return letters[n-4]; if(n>=30&&n<=39)return digits[n-30];
    if(n>=58&&n<=69)return functions[n-58];
#define TPL_KEY(x) case Key::x:return #x
    switch(k) {
    TPL_KEY(escape); TPL_KEY(enter); TPL_KEY(space); TPL_KEY(tab); TPL_KEY(backspace);
    TPL_KEY(left); TPL_KEY(right); TPL_KEY(up); TPL_KEY(down); TPL_KEY(left_shift); TPL_KEY(right_shift);
    TPL_KEY(left_control); TPL_KEY(right_control); TPL_KEY(left_alt); TPL_KEY(right_alt);
    TPL_KEY(home); TPL_KEY(end); TPL_KEY(insert); TPL_KEY(del); TPL_KEY(page_up); TPL_KEY(page_down);
    default:return "physical key";
    }
#undef TPL_KEY
}
void print_event(const Event& e) {
    std::printf("[window %llu] %s", (unsigned long long)e.window,event_name(e.type));
    switch(e.type) {
    case EventType::key_down:case EventType::key_up:
        std::printf(" %s (key=%u native=%lld)",key_name(static_cast<Key>(e.code)),e.code,(long long)e.native);break;
    case EventType::mouse_down:case EventType::mouse_up:{
        static constexpr const char* names[]={"left","middle","right","x1","x2"};
        std::printf(" %s (%u) at (%d,%d)",e.code<5?names[e.code]:"other",e.code,e.a,e.b);break;}
    case EventType::text:std::printf(" U+%04X",e.code);break;
    case EventType::touch_down:case EventType::touch_up:case EventType::touch_move:case EventType::touch_cancel:
    case EventType::pen_down:case EventType::pen_up:case EventType::pen_move:case EventType::pen_cancel:{
        auto a=pointer_attributes(e);std::printf(" id=%u position=(%d,%d)",e.code,e.a,e.b);
        if(a.has_pressure)std::printf(" pressure=%u",unsigned(a.pressure));
        if(a.has_tilt)std::printf(" tilt=(%.2f,%.2f)",a.tilt_x/100.,a.tilt_y/100.);break;}
    default:std::printf(" a=%d b=%d code=%u native=%lld",e.a,e.b,e.code,(long long)e.native);break;
    }
    std::printf(" t=%llu ns\n",(unsigned long long)e.time_ns);
}

void inventory() {
    std::puts("\n=== Native input inventory ===");
    unsigned count=0;
    auto status=enumerate_devices([](void* context,const DeviceInfo& device) noexcept {
        ++*static_cast<unsigned*>(context);
        constexpr std::array kinds{DeviceKind::keyboard,DeviceKind::mouse,DeviceKind::gamepad,
            DeviceKind::joystick,DeviceKind::touchpad,DeviceKind::touchscreen,DeviceKind::pen,
            DeviceKind::multitouch,DeviceKind::hid};
        constexpr const char* labels[]={"Keyboard","Mouse","Gamepad","Joystick","Touchpad","Touchscreen","Pen","Multitouch","HID"};
        if(device.kinds==DeviceKind::unknown)std::printf("Unclassified ");
        for(std::size_t i=0;i<kinds.size();++i)if(has_kind(device.kinds,kinds[i]))std::printf("%s ",labels[i]);
        if(device.native_id)std::printf("id=0x%llx ",(unsigned long long)device.native_id);
        if(!device.name.empty())std::printf("name=%.*s (source=%s) ",int(device.name.size()),device.name.data(),device.name_source==DeviceNameSource::hardware?"hardware":"system");
        else std::printf("name=<unavailable> ");
        if(!device.path.empty())std::printf("path=%.*s ",int(device.path.size()),device.path.data());
        if(device.vendor_id)std::printf("VID=%04X ",*device.vendor_id);
        if(device.product_id)std::printf("PID=%04X ",*device.product_id);
        if(device.usage_page)std::printf("page=%04X ",*device.usage_page);
        if(device.usage)std::printf("usage=%04X ",*device.usage);
        if(device.button_count)std::printf("buttons=%u ",*device.button_count);
        if(device.key_count)std::printf("keys=%u ",*device.key_count);
        if(device.function_key_count)std::printf("function_keys=%u ",*device.function_key_count);
        if(device.sample_rate)std::printf("sample_rate=%u ",*device.sample_rate);
        if(device.access==DeviceAccess::not_readable)std::printf("[not readable]");
        std::putchar('\n');return true;
    },&count);
    report("enumerate_devices",status);
    std::printf("Input interfaces: %u (not a unique physical-device count)\n",count);
#if TPL_HID
    unsigned hid_count=0;
    auto s=enumerate_hid([](void* context,std::string_view path) noexcept {
        ++*static_cast<unsigned*>(context); std::printf("HID interface: %.*s\n",int(path.size()),path.data());return true;
    },&hid_count);
    report("enumerate_hid",s);std::printf("tpl HID interfaces: %u (not a unique physical-device count)\n",hid_count);
#else
    std::puts("tpl HID module disabled at build time.");
#endif
}
void displays(Platform& p) {
    std::puts("\n=== Displays ===");
    std::size_t count=0;
    auto count_status=p.displays([](void* opaque,const DisplayInfo&) noexcept {++*static_cast<std::size_t*>(opaque);return true;},&count);
    if(!count_status){report("displays",count_status);return;}
    std::vector<std::uintptr_t> ids(count);
    struct Context {std::span<std::uintptr_t> ids;std::size_t used{};}; Context ctx{ids};
    auto s=p.displays([](void* opaque,const DisplayInfo& d) noexcept {
        auto& c=*static_cast<Context*>(opaque);
        if(c.used==c.ids.size()){std::puts("Display inventory changed; press F10 to rescan.");return false;}
        c.ids[c.used++]=d.id;
        if(!d.name.empty())std::printf("  Name: %.*s\n",int(d.name.size()),d.name.data());
        std::printf("Display %llu%s bounds=(%d,%d %ux%u) work=(%d,%d %ux%u) pixels=%ux%u Hz=%.2f scale=%.2f\n",(unsigned long long)d.id,d.primary?" primary":"",d.bounds.x,d.bounds.y,d.bounds.width,d.bounds.height,d.work_area.x,d.work_area.y,d.work_area.width,d.work_area.height,d.pixel_width,d.pixel_height,d.refresh_hz,d.scale);return true;
    },&ctx);report("displays",s);
    for(auto id:ctx.ids.first(ctx.used)){
        auto cap=p.display_capabilities(id);if(cap){auto text=[](Support v){return v==Support::yes?"yes":v==Support::no?"no":"unknown";};
            std::printf("  HDR capable=%s active=%s PQ=%s HLG=%s VRR capable=%s active=%s rotation=%u color space=%u\n",text(cap->hdr_supported),text(cap->hdr_active),text(cap->hdr_pq),text(cap->hdr_hlg),text(cap->vrr_supported),text(cap->vrr_active),unsigned(cap->rotation),unsigned(cap->active_color_space));
            if(cap->bits_per_component)std::printf("  %u bits/component\n",*cap->bits_per_component);
            if(cap->max_luminance_nits)std::printf("  Peak luminance %.2f nits\n",*cap->max_luminance_nits);
            if(cap->min_luminance_nits)std::printf("  Min luminance %.4f nits\n",*cap->min_luminance_nits);
            if(cap->max_full_frame_nits)std::printf("  Full frame luminance %.2f nits\n",*cap->max_full_frame_nits);
            if(cap->sdr_white_nits)std::printf("  SDR white %.2f nits\n",*cap->sdr_white_nits);
            if(cap->edr_potential)std::printf("  EDR potential %.2f\n",*cap->edr_potential);
            if(cap->physical_width_mm&&cap->physical_height_mm)std::printf("  Physical size %u x %u mm\n",*cap->physical_width_mm,*cap->physical_height_mm);
        }else report("display_capabilities",cap.error());
        std::printf("  Modes for %llu:\n",(unsigned long long)id);auto modes=p.display_modes(id,[](void*,const DisplayMode& m) noexcept {std::printf("    %ux%u %.2f Hz %u bpp%s%s\n",m.width,m.height,m.refresh_hz,m.bits_per_pixel,m.current?" current":"",m.preferred?" preferred":"");return true;});report("display_modes",modes);}
}
void geometry(Platform& p,Window w) {
    auto s=p.metrics(w);if(!s){report("metrics",s.error());return;}
    std::printf("Window %llu client=(%d,%d %ux%u) frame=(%d,%d %ux%u) scale=%.2f\n",(unsigned long long)w,s->client.x,s->client.y,s->client.width,s->client.height,s->frame.x,s->frame.y,s->frame.width,s->frame.height,s->scale);
    auto n=p.native_handle(w);if(n)std::printf("  backend=%s native=0x%llx connection=%p\n",backend_name(n->backend),(unsigned long long)n->window,n->connection);else report("native_handle",n.error());
}
#if TPL_GAMEPAD
struct PadDemo {
    Gamepads pads; bool ready{},enabled=true; std::vector<GamepadState> previous; std::vector<bool> errors;
    Clock::time_point next_sample{},next_refresh{},rumble_stop{}; bool vibrating{};
    void stop_rumble(){if(vibrating){for(std::uint32_t i=0;i<previous.size();++i)if(previous[i].connected&&i<pads.count())report("stop rumble",pads.rumble(i,0,0));vibrating=false;}}
    void sample(Clock::time_point now,bool force=false) {
        if(!ready||!enabled)return;
        if(vibrating&&now>=rumble_stop)stop_rumble();
        if(force||now>=next_refresh){report("gamepad refresh",pads.refresh());next_refresh=now+1s;}
        if(!force&&now<next_sample)return;
        const auto count=pads.count();
        for(std::size_t i=count;i<previous.size();++i)if(previous[i].connected)std::printf("Pad slot %zu removed\n",i);
        previous.resize(count);errors.resize(count);
        bool any=false;unsigned connected=0;
        static constexpr std::array buttons{PadButton::up,PadButton::down,PadButton::left,PadButton::right,PadButton::start,PadButton::back,PadButton::left_stick,PadButton::right_stick,PadButton::left_shoulder,PadButton::right_shoulder,PadButton::a,PadButton::b,PadButton::x,PadButton::y,PadButton::guide,PadButton::left_trigger_button,PadButton::right_trigger_button,PadButton::touchpad,PadButton::share,PadButton::misc1,PadButton::misc2,PadButton::misc3,PadButton::paddle_left1,PadButton::paddle_left2,PadButton::paddle_right1,PadButton::paddle_right2,PadButton::capture,PadButton::microphone,PadButton::c,PadButton::z};
        static constexpr const char* names[]={"D-pad up","D-pad down","D-pad left","D-pad right","Start","Back","L3","R3","LB","RB","A","B","X","Y","Guide","LT button","RT button","Touchpad","Share","Misc1","Misc2","Misc3","Left paddle 1","Left paddle 2","Right paddle 1","Right paddle 2","Capture","Microphone","C","Z"};
        for(std::uint32_t i=0;i<count;++i) {
            auto pad=pads.read(i);if(!pad){if(!errors[i])report("gamepad read",pad.error());errors[i]=true;continue;}errors[i]=false;
            const auto& old=previous[i];
            if(old.connected!=pad->connected)std::printf("Pad slot %u %s\n",i,pad->connected?"connected":"disconnected");
            if(pad->connected) {
                any=true;++connected;
                if(force||!old.connected){auto n=pads.raw_buttons(i);if(n){std::vector<NativeButton> raw(*n);auto got=pads.raw_buttons(i,raw);if(got){for(std::size_t k=0;k<*got;++k)std::printf("Pad %u native button=%u held=%d\n",i,raw[k].code,int(raw[k].down));}else report("raw pad buttons",got.error());}else if(n.error().code!=Error::unsupported)report("raw pad buttons",n.error());}
                if(force||!old.connected||pad->buttons!=old.buttons||pad->lx!=old.lx||pad->ly!=old.ly||pad->rx!=old.rx||pad->ry!=old.ry||pad->lt!=old.lt||pad->rt!=old.rt) {
                    std::printf("Pad %u buttons=0x%08X sticks=(%d,%d) (%d,%d) triggers=(%u,%u) packet=%u\n",i,unsigned(pad->buttons),int(pad->lx),int(pad->ly),int(pad->rx),int(pad->ry),unsigned(pad->lt),unsigned(pad->rt),pad->packet);
                }
                for(std::size_t b=0;b<buttons.size();++b)if(pad->pressed(buttons[b],old)||pad->released(buttons[b],old))std::printf("Pad %u %s %s\n",i,names[b],pad->down(buttons[b])?"pressed":"released");
            }
            previous[i]=*pad;
        }
        if(force)std::printf("Gamepad slots: %u, connected: %u (slot IDs are backend-dependent)\n",count,connected);
        next_sample=now+(any?8ms:1000ms);
    }
    void toggle(){if(!ready)return;stop_rumble();enabled=!enabled;std::printf("Gamepad polling %s\n",enabled?"enabled":"disabled (true idle when no other deadlines)");if(enabled)sample(Clock::now(),true);}
    void rumble(){if(!ready||!enabled)return;stop_rumble();for(std::uint32_t i=0;i<previous.size();++i)if(previous[i].connected){auto s=pads.rumble(i,16000,24000);result("gamepad rumble",s);if(s)vibrating=true;}if(vibrating)rumble_stop=Clock::now()+250ms;}
    Clock::time_point deadline() const {if(!ready||!enabled)return Clock::time_point::max();auto t=std::min(next_sample,next_refresh);if(vibrating)t=std::min(t,rumble_stop);return t;}
};
#endif
constexpr auto icon=[] consteval {std::array<std::uint32_t,32*32> pixels{};for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)if(x>=4&&x<28&&y>=4&&y<28)pixels[y*32+x]=0xff2188cc;return pixels;}();
constexpr auto alternate=[] consteval {auto pixels=icon;for(auto& x:pixels)if(x)x=0xffeeeeee;return pixels;}();
void help() {
    std::puts("\n=== Controls (on key release, either window) ===\n"
        "F1/F2/F3 attention brief/until focused/cancel\n"
        "F4/F5/F6/F7 system/custom/animated/default cursor\n"
        "F8/F9 taskbar progress on/off; F10 displays/HDR/VRR; F11 copy; F12 paste; F14 center\n"
        "1 rescan devices; 2 create/destroy second window; 3 geometry\n"
        "4 toggle fullscreen; 5 toggle border; 6 minimize; 7 maximize; 8 restore\n"
        "9 toggle always on top; 0 toggle opacity; R resize; T title; M move\n"
        "C toggle cursor confinement; H toggle cursor visibility; W warp cursor\n"
        "P toggle gamepad polling; V test 250 ms rumble; L toggle motion logging\n"
        "B toggle mouse capture; N toggle resizable; F13 rescan\n"
        "O set demo icon; J toggle demo size limits\n"
        "D cycle system/light/dark theme; X toggle maximize; Z toggle minimize\n"
        "Y toggle caption/text/border colors; K cycle native corner style; Q cycle backdrop\n"
        "S show/hide secondary; U raise main; F focus main; I print held input state\n"
        "E native message; G native file dialog; --opengl startup option when built\n"
        "Escape closes the demo. Window controls target the main window. Drop files onto it.\n"
        "Some features are unavailable on certain backends; status is printed explicitly.");
}
}
int main(int argc,char** argv) {
    using namespace tpl;
    // Immediate diagnostic output, not a library performance setting.
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Platform p;
    bool use_gl=argc>1&&std::string_view(argv[1])=="--opengl";
#if !TPL_OPENGL
    if(use_gl){std::puts("Build with TPL_OPENGL=ON to use this option.");return 1;}
#endif
    Config cfg{.event_mode=EventMode::events,.raw_mouse=true,
        .error_handler=[](void*,AsyncError e) noexcept {report("async operation",e.status);},
        .drop_handler=[](void*,Window w,std::string_view path) noexcept {std::printf("[window %llu] file dropped: %.*s\n",(unsigned long long)w,int(path.size()),path.data());},
        .raw_keyboard=true,
        .raw_handler=[](void*,Window w,const RawSample& r) noexcept {if(r.kind==RawKind::keyboard)std::printf("[window %llu] raw keyboard id=0x%llx key=%u released=%d flags=0x%X\n",(unsigned long long)w,(unsigned long long)r.device,r.code,int(r.released),r.flags);else if(r.flags)std::printf("[window %llu] raw mouse id=0x%llx buttons=0x%X wheel=%d\n",(unsigned long long)w,(unsigned long long)r.device,r.flags,r.wheel);},
        .composition_handler=[](void*,Window w,std::string_view preedit,std::uint32_t cursor) noexcept {std::printf("[window %llu] IME preedit=%.*s cursor=%u\n",(unsigned long long)w,int(preedit.size()),preedit.empty()?"":preedit.data(),cursor);}};
    auto init=p.init(cfg);
    if(!init&&init.code==Error::unsupported){report("init with optional raw input/IME",init);cfg.raw_mouse=false;cfg.raw_keyboard=false;cfg.raw_handler=nullptr;cfg.composition_handler=nullptr;init=p.init(cfg);}
    if(!init){report("init",init);return 1;}
    std::printf("tpl comprehensive demo, backend=%s\n",backend_name(p.backend()));
    auto window=p.create({.title="tpl | window and input demo",.width=1000,.height=640,.graphics=use_gl?GraphicsApi::opengl:GraphicsApi::automatic});
    if(!window){report("create",window.error());(void)p.shutdown();return 1;}
    Window main=*window,secondary=0;
    ButtonState held;
#if TPL_OPENGL
    gl::Context graphics;
    if(use_gl){auto s=graphics.create(p,main);if(!s){report("OpenGL context",s);(void)p.shutdown();return 1;}result("OpenGL context",s);result("OpenGL initial drawable",graphics.resize(1000,640));result("OpenGL present",graphics.swap());}
#endif
#if TPL_DX12
    if(p.backend()==Backend::win32)std::puts("DX12 adapter built; use tpl::dx12::create_swapchain with your renderer's DIRECT queue.");
#endif
    // Keep the native window appearance and default limits until requested.
    result("file drops",p.window_action(main,WindowAction::accept_files,1));
    const std::array<ImageCursorFrame,2> frames{{{{icon,32,32},250000000,16,16},{{alternate,32,32},250000000,16,16}}};
    ImageCursorAnimation anim;result("cursor animation init",anim.init(frames));
    inventory();displays(p);geometry(p,main);
#if TPL_VULKAN
    for(auto extension:tpl::vulkan::required_extensions(p.backend()))std::printf("Vulkan WSI extension: %s\n",extension);
#endif
#if TPL_GAMEPAD
    PadDemo pads;auto pad_status=pads.pads.init();pads.ready=bool(pad_status);report("gamepad init",pad_status);pads.sample(Clock::now(),true);
#else
    std::puts("Gamepad module disabled at build time.");
#endif
    for(const auto& e:p.events())print_event(e); // synchronous creation events, where provided
    help();
    bool quit=false,ok=true,animated=false,clipboard_pending=false,log_motion=true;
    bool limited=false,full=false,bordered=true,top=false,transparent=false,confined=false,hidden=false,capture=false,resizable=true,big=true,second_visible=true;
    Theme theme=Theme::system; CornerStyle corners=CornerStyle::system; Backdrop backdrop=Backdrop::system;
    bool maximizable=true,minimizable=true,custom_colors=false;
    Clock::time_point animation_start{};
    auto toggle=[&](const char* name,WindowAction action,bool& value){auto s=p.window_action(main,action,!value);result(name,s);if(s)value=!value;};
    std::vector<Key> actions;
    for(;;) {
        if(auto s=p.update();!s){report("update",s);ok=false;break;}
        bool close_secondary=false,rescan=false,display_change=false,drawable_changed=false;
        actions.clear();
        const auto consumed_events=p.events().size();
        // All changes to the platform happen AFTER this borrowed event view is consumed.
        for(const auto& e:p.events()) {
            report("button tracking",held.apply(main,e));
            if(log_motion||(e.type!=EventType::mouse_move&&e.type!=EventType::raw_mouse))print_event(e);
            if(e.type==EventType::close_requested){if(e.window==main)quit=true;else if(e.window==secondary)close_secondary=true;}
            if(e.type==EventType::key_down&&e.code==unsigned(Key::escape))quit=true;
            if(e.type==EventType::key_up)actions.push_back(static_cast<Key>(e.code));
            if(e.type==EventType::device_changed)rescan=true;
            if(e.type==EventType::display_changed)display_change=true;
            if(e.window==main&&(e.type==EventType::pixel_resized||e.type==EventType::exposed))drawable_changed=true;
            if(e.window==main&&e.type==EventType::focus_lost)confined=false;
        }
        if(quit)break;
        if(auto s=p.state_view(main);!s){report("state_view",s.error());ok=false;break;}else if((*s)->close_requested)break;
#if TPL_OPENGL
        if(use_gl&&drawable_changed){auto st=p.state_view(main);if(st&&(*st)->pixel_width&&(*st)->pixel_height){result("OpenGL drawable resize",graphics.resize((*st)->pixel_width,(*st)->pixel_height));report("OpenGL present",graphics.swap());}}
#endif
        if(close_secondary){auto s=p.destroy(secondary);result("destroy second window",s);if(s)secondary=0;}
        for(auto key:actions) {
            switch(key) {
            case Key::f1:result("flash brief",p.flash(main,Attention::brief));break;
            case Key::f2:result("flash until focused",p.flash(main,Attention::until_focused));break;
            case Key::f3:result("cancel flash",p.flash(main,Attention::cancel));break;
            case Key::f4:animated=false;hidden=false;result("system cursor",p.set_cursor(main,SystemCursor::hand));break;
            case Key::f5:animated=false;hidden=false;result("custom cursor",p.set_cursor(main,{icon,32,32},16,16));break;
            case Key::f6:animated=true;hidden=false;anim.reset();animation_start=Clock::now();break;
            case Key::f7:animated=false;hidden=false;result("default cursor",p.set_cursor(main,SystemCursor::arrow));break;
            case Key::f8:result("taskbar progress",p.taskbar_progress(main,ProgressState::normal,650));break;
            case Key::f9:result("clear progress",p.taskbar_progress(main,ProgressState::none));break;
            case Key::f10:display_change=true;break;
            case Key::f14:result("center window",p.center_window(main));break;
            case Key::f11:result("copy clipboard",p.set_clipboard("tpl demo clipboard"));break;
            case Key::f12:{auto s=p.request_clipboard();result("request clipboard",s);clipboard_pending=bool(s);break;}
            case Key::digit1:case Key::f13:rescan=true;break;
            case Key::digit2:if(secondary){auto s=p.destroy(secondary);result("destroy second window",s);if(s)secondary=0;}else{auto w=p.create({.title="tpl | secondary window",.width=480,.height=320});if(w){secondary=*w;second_visible=true;geometry(p,secondary);}else report("create second window",w.error());}break;
            case Key::digit3:geometry(p,main);if(secondary)geometry(p,secondary);break;
            case Key::digit4:toggle("fullscreen",WindowAction::fullscreen,full);break;
            case Key::digit5:toggle("border",WindowAction::bordered,bordered);break;
            case Key::digit6:result("minimize",p.window_action(main,WindowAction::minimize));break;
            case Key::digit7:result("maximize",p.window_action(main,WindowAction::maximize));break;
            case Key::digit8:result("restore",p.window_action(main,WindowAction::restore));break;
            case Key::digit9:toggle("always on top",WindowAction::always_on_top,top);break;
            case Key::digit0:{auto s=p.window_action(main,WindowAction::opacity,transparent?1000:650);result("opacity",s);if(s)transparent=!transparent;break;}
            case Key::r:{auto s=p.resize(main,big?800:1000,big?480:640);result("resize",s);if(s)big=!big;break;}
            case Key::t:result("title",p.title(main,"tpl | title changed"));break;
            case Key::m:result("move",p.window_action(main,WindowAction::move,100,100));break;
            case Key::c:toggle("confine cursor",WindowAction::mouse_confine,confined);break;
            case Key::b:toggle("mouse capture",WindowAction::mouse_capture,capture);break;
            case Key::n:toggle("resizable",WindowAction::resizable,resizable);break;
            case Key::x:toggle("maximizable",WindowAction::maximizable,maximizable);break;
            case Key::z:toggle("minimizable",WindowAction::minimizable,minimizable);break;
            case Key::d:{theme=static_cast<Theme>((static_cast<unsigned>(theme)+1)%3);result(theme==Theme::system?"theme system":theme==Theme::light?"theme light":"theme dark",p.set_theme(main,theme));break;}
            case Key::y:{custom_colors=!custom_colors;result("caption color",p.set_caption_color(main,custom_colors?std::optional<Rgb>{Rgb{28,36,50}}:std::nullopt));result("caption text color",p.set_caption_text_color(main,custom_colors?std::optional<Rgb>{Rgb{240,240,240}}:std::nullopt));result("border color",p.set_border_color(main,custom_colors?std::optional<Rgb>{Rgb{70,85,110}}:std::nullopt));break;}
            case Key::k:corners=static_cast<CornerStyle>((static_cast<unsigned>(corners)+1)%4);result("corner style",p.set_corner_style(main,corners));break;
            case Key::q:backdrop=static_cast<Backdrop>((static_cast<unsigned>(backdrop)+1)%5);result("backdrop",p.set_backdrop(main,backdrop));break;
            case Key::o:result("window icon",p.set_icon(main,{icon,32,32}));break;
            case Key::j:{auto s=p.size_limits(main,limited?SizeLimits{}:SizeLimits{320,200,1920,1080});result("size limits",s);if(s)limited=!limited;break;}
            case Key::h:{animated=false;auto s=p.set_cursor(main,hidden?SystemCursor::arrow:SystemCursor::hidden);result("cursor visibility",s);if(s)hidden=!hidden;break;}
            case Key::w:result("warp cursor",p.warp_cursor(main,100,100));break;
            case Key::s:if(secondary){auto s=p.show(secondary,!second_visible);result("show/hide second window",s);if(s)second_visible=!second_visible;}break;
            case Key::u:result("raise window",p.window_action(main,WindowAction::raise));break;
            case Key::f:result("focus window",p.window_action(main,WindowAction::focus));break;
            case Key::i:{auto state=p.state_view(main);if(state){const auto& in=(*state)->input;std::printf("Held input: cursor=(%d,%d) buttons=0x%08X delta=(%lld,%lld) wheel=(%lld,%lld) focused=%d\n",in.x,in.y,in.buttons,(long long)in.dx,(long long)in.dy,(long long)in.wheel_x,(long long)in.wheel_y,int(in.focused));for(unsigned k=1;k<Input::key_capacity;++k)if(in.key(k))std::printf("  held %s (key=%u)\n",key_name(static_cast<Key>(k)),k);}else report("state_view",state.error());for(auto b:held.held())std::printf("  held domain=%u code=%u\n",unsigned(b.domain),b.code);break;}
#if TPL_DIALOGS
            case Key::e:{auto r=dialog::message(p,main,{"tpl","Native message dialog",dialog::Buttons::yes_no_cancel,dialog::Icon::information});if(r)std::printf("Dialog choice: %u\n",unsigned(*r));else report("message dialog",r.error());break;}
            case Key::g:{auto r=dialog::file(p,main,{dialog::FileMode::open,"Select files",true},[](void*,std::string_view path)noexcept{std::printf("Selected: %.*s\n",int(path.size()),path.data());return true;});if(r)std::printf("File dialog accepted: %d\n",int(*r));else report("file dialog",r.error());break;}
#endif
            case Key::l:log_motion=!log_motion;std::printf("Motion logging %s\n",log_motion?"on":"off");break;
#if TPL_GAMEPAD
            case Key::p:pads.toggle();break;case Key::v:pads.rumble();break;
#endif
            default:break;
            }
        }
        if(rescan){inventory();
#if TPL_GAMEPAD
            pads.sample(Clock::now(),true);
#endif
        }
        if(display_change)displays(p);
        if(clipboard_pending) {
            auto size=p.clipboard();if(size){std::vector<char> text(*size+1,'\0');auto r=p.clipboard(std::span<char>(text.data(),*size));if(r){std::printf("Clipboard: %s\n",text.data());clipboard_pending=false;}else if(r.error().code!=Error::buffer_too_small){report("clipboard read",r.error());clipboard_pending=false;}}
            else if(size.error().code!=Error::not_ready){report("clipboard size",size.error());clipboard_pending=false;}
        }
        auto now=Clock::now();auto deadline=Clock::time_point::max();
#if TPL_GAMEPAD
        pads.sample(now);deadline=pads.deadline();
#endif
        if(animated){auto elapsed=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now-animation_start).count());auto s=anim.update(p,main,elapsed);if(!s){report("animated cursor",s);animated=false;}else{auto delay=anim.next_delay_ns(elapsed);if(delay!=UINT64_MAX)deadline=std::min(deadline,now+std::chrono::nanoseconds(delay));}}
        // Win32/AppKit can deliver synchronous events during window mutations.
        // Report those before the next update clears the borrowed event buffer.
        for(const auto& e:p.events().subspan(consumed_events)) {
            report("button tracking",held.apply(main,e));
            if(log_motion||(e.type!=EventType::mouse_move&&e.type!=EventType::raw_mouse))print_event(e);
        }
        // An event-driven desktop demo, not a render benchmark. P disables pad sampling.
        // With no deadlines, use the backend's true indefinite wait.
        std::uint32_t timeout=UINT32_MAX;
        if(deadline!=Clock::time_point::max()){auto remaining=std::chrono::ceil<std::chrono::milliseconds>(deadline-Clock::now()).count();timeout=static_cast<std::uint32_t>(std::clamp<std::int64_t>(remaining,0,UINT32_MAX-1));}
        if(auto s=p.wait(timeout);!s){report("wait",s);ok=false;break;}
    }
#if TPL_GAMEPAD
    if(pads.ready){pads.stop_rumble();pads.pads.shutdown();}
#endif
#if TPL_OPENGL
    if(graphics.valid()){auto r=graphics.destroy();report("OpenGL destroy",r);if(!r)ok=false;}
#endif
    auto s=p.shutdown();report("shutdown",s);std::puts("tpl demo stopped.");return ok&&s?0:1;
}
