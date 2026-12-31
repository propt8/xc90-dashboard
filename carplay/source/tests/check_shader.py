"""Compile the actual CarPlay shaders and check full coverage in an ES 2 context."""
import ctypes as C
import sys, re, glfw

source=open(sys.argv[1]).read().split('const char *src[]={')[1].split('};')[0]
pieces=re.findall('"([^"]+)"',source)
pieces=[s.replace('\\n','\n') for s in pieces]
assert glfw.init()
glfw.window_hint(glfw.CLIENT_API,glfw.OPENGL_ES_API)
glfw.window_hint(glfw.CONTEXT_CREATION_API,glfw.EGL_CONTEXT_API)
glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR,2)
w=glfw.create_window(748,808,'XC90 viewport',None,None)
assert w
glfw.make_context_current(w)
g=C.CDLL("libGLESv2.so.2")
def program(fragment):
    prog=g.glCreateProgram()
    ok=C.c_int()
    for kind,string in [(0x8B31,pieces[0]),(0x8B30,fragment)]:
        shader=g.glCreateShader(kind)
        g.glShaderSource(shader,1,C.byref(C.c_char_p(string.encode())),None)
        g.glCompileShader(shader)
        g.glGetShaderiv(shader,0x8B81,C.byref(ok))
        if not ok.value:
            text=C.create_string_buffer(1024)
            g.glGetShaderInfoLog(shader,len(text),None,text)
            raise ValueError(text.value)
        g.glAttachShader(prog,shader)
    g.glBindAttribLocation(prog,0,b'p')
    g.glLinkProgram(prog)
    g.glGetProgramiv(prog,0x8B82,C.byref(ok))
    assert ok.value
    g.glUseProgram(prog)
    return prog
prog=program(''.join(pieces[1:]))
corners=(C.c_float*8)(-1,-1,1,-1,-1,1,1,1)
g.glEnableVertexAttribArray(0)
g.glVertexAttribPointer(0,2,0x1406,0,0,corners)
# Exercise the phone's padded full view and compact view with the real
# luminance/chroma texture formats. Dark padding must never bleed in.
tex=(C.c_uint*2)()
g.glGenTextures(2,tex)
def render(width,height,cut,rows,radius,stripes=False):
    W,H=912,808
    bright=(b'\xc8\x32'*(cut//2) if stripes else b'\xc8'*cut)
    luma=(bright+b'\0'*(W-cut))*rows+b'\0'*(W*(H-rows))
    for i,(name,fmt,data) in enumerate([(b'luma',0x1909,luma),(b'chroma',0x190A,b'\x80'*(W*H//2))]):
        g.glActiveTexture(0x84C0+i)
        g.glBindTexture(0x0DE1,tex[i])
        for k in range(4):
            g.glTexParameteri(0x0DE1,0x2800+k,0x2601 if k<2 else 0x812F)
        g.glTexImage2D(0x0DE1,0,fmt,W>>i,H>>i,0,fmt,0x1401,data)
        g.glUniform1i(g.glGetUniformLocation(prog,name),i)
    g.glUniform2f(g.glGetUniformLocation(prog,b'crop'),*map(C.c_float,[cut/W,rows/H]))
    g.glUniform4f(g.glGetUniformLocation(prog,b'last'),*map(C.c_float,[(cut-.5)/W,(rows-.5)/H,(cut-1)/W,(rows-1)/H]))
    bend=(width/2/radius,height/2/radius,1/radius) if radius else (0,0,1)
    g.glUniform3f(g.glGetUniformLocation(prog,b'bend'),*map(C.c_float,bend))
    g.glViewport(0,0,width,height)
    g.glClearColor(*map(C.c_float,[1,1,1,1]))
    g.glClear(0x4000)
    g.glDrawArrays(5,0,4)
    pixels=(C.c_ubyte*(width*height*4))()
    g.glReadPixels(0,0,width,height,0x1908,0x1401,pixels)
    assert g.glGetError()==0
    return lambda x,y: pixels[4*((height-y-1)*width+x)]
for h,cut,rows,r in [(808,748,808,0),(397,912,484,33),(808,748,808,40)]:
    at=render(748,h,cut,rows,r)
    for x,y in [(0,h//2),(747,h//2),(374,0),(374,h-1),(100,300),(684,65),(684,169)]:
        assert abs(at(x,y)-200)<=2,(x,y,at(x,y))
    for x in (0,747):
        for y in (0,h-1):
            assert abs(at(x,y)-(0 if r else 200))<=2
at=render(748,808,748,808,40,True)
assert all(abs(at(x,400)-(50 if x%2 else 200))<=2 for x in range(748))
print("PASS: GL ES 2, compact and full projections, edge coverage and single-pixel detail")
# Exercise the exact fragment shader used with imported OMX buffers. An
# ordinary texture stands in for the driver-specific EGLImage attachment.
from pathlib import Path
src=Path(sys.argv[1]).with_name('eglimage.h').read_text()
prog=program(src.split('R"GLSL(')[1].split(')GLSL"')[0])
pitch,rows=768,832
g.glActiveTexture(0x84C0)
g.glBindTexture(0x0DE1,tex[0])
g.glUniform1i(g.glGetUniformLocation(prog,b'image'),0)
g.glUniform2f(g.glGetUniformLocation(prog,b'crop'),*map(C.c_float,[748,808]))
g.glUniform4f(g.glGetUniformLocation(prog,b'extent'),*map(C.c_float,[748,808,pitch/4,rows]))
for mode in (1,2):
    line=bytes([40,80,120,160] if mode==1 else [120,80,40,160])*187+bytes(20)
    data=line*808+bytes(pitch*(rows-808))+bytes([128])*(pitch*rows//2)
    g.glTexImage2D(0x0DE1,0,0x1908,pitch//4,rows*3//2,0,0x1908,0x1401,data)
    g.glUniform1i(g.glGetUniformLocation(prog,b'mode'),mode)
    g.glDrawArrays(5,0,4)
    for y in (0,400,807):
        line=(C.c_ubyte*(748*4))()
        g.glReadPixels(0,y,748,1,0x1908,0x1401,line)
        assert not g.glGetError()
        assert all(abs(line[x*4]-40*(1+x%4))<=2 for x in range(748)), (mode,y,list(line[:16]))
print('PASS: packed RGBA and BGRA, padded NV12, first and last rows')
glfw.terminate()
