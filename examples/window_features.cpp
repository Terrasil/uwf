#include <tpl/platform.hpp>
#include <tpl/image_cursor_animation.hpp>
#include <array>
#include <chrono>
int main(){using namespace tpl;Platform p;if(!p.init())return 1;
 auto w=p.create({.title="tpl window features",.width=800,.height=600});if(!w){(void)p.shutdown();return 1;}
 constexpr auto image=[] consteval {std::array<uint32_t,32*32> pixels{};for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)pixels[y*32+x]=(x>=4&&x<28&&y>=4&&y<28)?0xff2188cc:0;return pixels;}();
 constexpr auto alternate=[] consteval {std::array<uint32_t,32*32> pixels{};for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)pixels[y*32+x]=(x>=4&&x<28&&y>=4&&y<28)?0xffeeeeee:0;return pixels;}();
 const std::array<ImageCursorFrame,2> frames{{{{image,32,32},250000000,16,16},{{alternate,32,32},250000000,16,16}}};ImageCursorAnimation anim;
 (void)p.set_icon(*w,{image,32,32});(void)p.size_limits(*w,{320,200,1920,1080});(void)anim.init(frames);
 const auto start=std::chrono::steady_clock::now();bool animated=false;bool ok=true;
 for(;;){auto frame=p.update(*w);if(!frame){ok=false;break;}if(!*frame)break;auto s=p.state_view(*w);if(!s){ok=false;break;}if((*s)->input.key(Key::escape))break;
 for(const auto& e:p.events())if(e.type==EventType::key_down){switch(static_cast<Key>(e.code)){
 case Key::f1:(void)p.flash(*w,Attention::brief);break;case Key::f2:(void)p.flash(*w,Attention::until_focused);break;case Key::f3:(void)p.flash(*w,Attention::cancel);break;
 case Key::f4:animated=false;(void)p.set_cursor(*w,SystemCursor::hand);break;case Key::f5:animated=false;(void)p.set_cursor(*w,{image,32,32},16,16);break;
 case Key::f6:animated=true;anim.reset();break;case Key::f7:animated=false;(void)p.set_cursor(*w,SystemCursor::arrow);break;
 case Key::f8:(void)p.taskbar_progress(*w,ProgressState::normal,650);break;case Key::f9:(void)p.taskbar_progress(*w,ProgressState::none);break;default:break;}}
 if(animated){auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();if(auto status=anim.update(p,*w,static_cast<uint64_t>(elapsed));!status)animated=false;}
 // Demo only; production renders here instead of idling.
 if(!p.wait(8)){ok=false;break;}}
 auto stopped=p.shutdown();return ok&&stopped?0:1;}
