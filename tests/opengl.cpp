#include <uwf/uwf.hpp>
#include <cstdio>
int main(){using namespace uwf;gl::Context ctx; if(ctx.swap().code!=Error::not_initialized)return 1;Platform p;if(!p.init())return 2;auto w=p.create({.title="OpenGL smoke test",.width=320,.height=200,.graphics=GraphicsApi::opengl});if(!w){(void)p.shutdown();return 3;}
    auto s=ctx.create(p,*w,{.alpha=0});if(!s){std::printf("OpenGL create: %u native=%lld\n",unsigned(s.code),(long long)s.native);(void)p.shutdown();return 4;}
#if defined(_WIN32) && defined(__i386__)
    using GetString=const unsigned char*(__stdcall*)(unsigned);
#else
    using GetString=const unsigned char*(*)(unsigned);
#endif
    auto get=reinterpret_cast<GetString>(ctx.proc("glGetString"));int result=0;if(!get||!get(0x1f02))result=5;else std::printf("OpenGL version: %s\n",get(0x1f02));
    if(!ctx.resize(320,200)||!ctx.swap()||!ctx.release_current()||!ctx.make_current())result=6;
    if(!ctx.destroy())result=7;if(!p.shutdown())result=8;return result;
}
