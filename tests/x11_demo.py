# Run with: xvfb-run -a -s '-screen 0 1600x1000x24' python3 tests/x11_demo.py build/tpl_example
# Requires libX11 and libXtst. Sends input through the X server, not directly into tpl.
import ctypes as C
import subprocess, time, sys, tempfile
X=C.CDLL('libX11.so.6'); T=C.CDLL('libXtst.so.6')
D=C.c_void_p; W=C.c_ulong; I=C.c_int; U=C.c_uint
for lib, name, args, rest in [
 (X,'XOpenDisplay',[C.c_char_p],D), (X,'XDefaultRootWindow',[D],W),
 (X,'XQueryTree',[D,W,C.POINTER(W),C.POINTER(W),C.POINTER(C.POINTER(W)),C.POINTER(U)],I),
 (X,'XFree',[D],I), (X,'XSetInputFocus',[D,W,I,W],I), (X,'XSync',[D,I],I),
 (X,'XCloseDisplay',[D],I), (X,'XStringToKeysym',[C.c_char_p],W), (X,'XKeysymToKeycode',[D,W],C.c_ubyte),
 (T,'XTestFakeKeyEvent',[D,U,I,W],I), (T,'XTestFakeButtonEvent',[D,U,I,W],I),
 (T,'XTestFakeRelativeMotionEvent',[D,I,I,W],I),
 (T,'XTestFakeMotionEvent',[D,I,I,I,W],I)]:
 f=getattr(lib,name);f.argtypes=args;f.restype=rest
with tempfile.TemporaryFile() as output:
 p=subprocess.Popen([sys.argv[1]],stdout=output,stderr=subprocess.STDOUT)
 d=X.XOpenDisplay(None);assert d
 def content():
  # pread does not move the writer's file offset
  import os
  return os.pread(output.fileno(),1000000,0).decode('utf-8','replace')
 def await_output(needle):
  for _ in range(150):
   if needle in content(): return
   if p.poll() is not None: break
   time.sleep(.02)
  raise AssertionError(f'missing {needle!r}\n{content()}')
 def key(name):
  code=X.XKeysymToKeycode(d,X.XStringToKeysym(name.encode()));assert code
  T.XTestFakeKeyEvent(d,code,1,0);T.XTestFakeKeyEvent(d,code,0,0);X.XSync(d,0)
 try:
  await_output('Some features are unavailable')
  root=X.XDefaultRootWindow(d); rr=W(); parent=W(); ch=C.POINTER(W)(); n=U()
  assert X.XQueryTree(d,root,C.byref(rr),C.byref(parent),C.byref(ch),C.byref(n)) and n.value
  child=ch[n.value-1]
  if ch: X.XFree(ch)
  X.XSetInputFocus(d,child,1,0)
  T.XTestFakeMotionEvent(d,0,40,50,0);X.XSync(d,0)
  key('a')
  T.XTestFakeButtonEvent(d,1,1,0);T.XTestFakeButtonEvent(d,1,0,0)
  T.XTestFakeButtonEvent(d,4,1,0);T.XTestFakeButtonEvent(d,4,0,0);X.XSync(d,0)
  await_output('mouse_up left (0) at (40,50)')
  T.XTestFakeRelativeMotionEvent(d,7,9,0);X.XSync(d,0)
  await_output('raw keyboard id=')
  await_output('raw mouse button id=')
  await_output('dx=7 dy=9')
  key('F4');await_output('[ok] system cursor')
  key('F5');await_output('[ok] custom cursor')
  key('F6');time.sleep(.35);key('F7');await_output('[ok] default cursor')
  key('F11');await_output('[ok] copy clipboard');key('F12');await_output('Clipboard: tpl demo clipboard')
  key('2');await_output('Window 2 client=');X.XSetInputFocus(d,child,1,0);X.XSync(d,0)
  key('2');await_output('[ok] destroy second window')
  key('d');await_output('theme light');key('d');await_output('theme dark')
  key('x');await_output('maximizable');key('z');await_output('minimizable')
  key('p');time.sleep(.05)
  key('Escape');p.wait(timeout=5)
  out=content();print(out)
  for expected in ['=== Native input inventory ===','=== Displays ===','key_down A (key=4','key_up A (key=4', 'mouse_down left (0) at (40,50)', 'mouse_up left (0) at (40,50)', 'scroll a=0 b=120','key_down escape (key=41','tpl demo stopped.']:
   assert expected in out,expected
  assert p.returncode==0
 finally:
  if p.poll() is None:p.kill();p.wait()
  X.XCloseDisplay(d)
