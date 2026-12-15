# Run on an isolated Xvfb display: xvfb-run -a -s "-screen 0 1600x1000x24" python3 tests/x11_demo.py build/tpl_example
# Requires libX11 and libXtst; sends simulated input via the X server, not directly into tpl.
import ctypes as C, subprocess, time, sys
X=C.CDLL('libX11.so.6'); T=C.CDLL('libXtst.so.6')
D=C.c_void_p; W=C.c_ulong; I=C.c_int; U=C.c_uint
for lib, name, args, rest in [(X,'XOpenDisplay',[C.c_char_p],D),(X,'XDefaultRootWindow',[D],W),(X,'XQueryTree',[D,W,C.POINTER(W),C.POINTER(W),C.POINTER(C.POINTER(W)),C.POINTER(U)],I),(X,'XFree',[D],I),(X,'XSetInputFocus',[D,W,I,W],I),(X,'XSync',[D,I],I),(X,'XCloseDisplay',[D],I),(T,'XTestFakeKeyEvent',[D,U,I,W],I),(T,'XTestFakeButtonEvent',[D,U,I,W],I),(T,'XTestFakeMotionEvent',[D,I,I,I,W],I)]:
 f=getattr(lib,name);f.argtypes=args;f.restype=rest
p=subprocess.Popen([sys.argv[1]],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
d=X.XOpenDisplay(None);assert d
try:
 root=X.XDefaultRootWindow(d); child=0
 for _ in range(100):
  rr=W(); parent=W(); ch=C.POINTER(W)(); n=U()
  assert X.XQueryTree(d,root,C.byref(rr),C.byref(parent),C.byref(ch),C.byref(n))
  if n.value: child=ch[n.value-1]
  if ch: X.XFree(ch)
  if child: break
  time.sleep(.02)
 assert child
 X.XSetInputFocus(d,child,1,0)
 T.XTestFakeMotionEvent(d,0,40,50,0)
 T.XTestFakeKeyEvent(d,38,1,0);T.XTestFakeKeyEvent(d,38,0,0)
 T.XTestFakeButtonEvent(d,1,1,0);T.XTestFakeButtonEvent(d,1,0,0)
 T.XTestFakeButtonEvent(d,4,1,0);T.XTestFakeButtonEvent(d,4,0,0)
 X.XSync(d,0);time.sleep(.1)
 T.XTestFakeKeyEvent(d,9,1,0);T.XTestFakeKeyEvent(d,9,0,0);X.XSync(d,0)
 out,_=p.communicate(timeout=5); print(out)
 for expected in ['Window created.', 'Key down: 4 (native 38)', 'Key up: 4 (native 38)', 'Button 0 down at (40, 50)', 'Button 0 up at (40, 50)', 'Wheel: 0 120', 'Key down: 41 (native 9)', 'tpl input demo stopped.']:
  assert expected in out, expected
 assert p.returncode==0
finally:
 if p.poll() is None: p.kill();p.wait()
 X.XCloseDisplay(d)
