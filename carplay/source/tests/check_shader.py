"""Compile the actual preview shaders and check control cutouts in an ES 2 context."""
import ctypes as C
import sys, re, glfw

source=open(sys.argv[1]).read().split('const char *src[]={')[1].split('};')[0]
pieces=re.findall('"([^"]+)"',source)
assert glfw.init()
glfw.window_hint(glfw.CLIENT_API,glfw.OPENGL_ES_API)
glfw.window_hint(glfw.CONTEXT_CREATION_API,glfw.EGL_CONTEXT_API)
glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR,2)
w=glfw.create_window(748,484,'XC90 viewport',None,None)
assert w
glfw.make_context_current(w)
g=C.CDLL("libGLESv2.so.2")
prog=g.glCreateProgram()
ok=C.c_int()
for kind,string in [(0x8B31,pieces[0]),(0x8B30,''.join(pieces[1:]))]:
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
g.glViewport(0,0,748,484)
g.glClearColor(*map(C.c_float,[1,1,1,1]))
corners=(C.c_float*8)(-1,-1,1,-1,-1,1,1,1)
g.glEnableVertexAttribArray(0)
g.glVertexAttribPointer(0,2,0x1406,0,0,corners)
def pixel(x,y):
    p=(C.c_ubyte*4)()
    g.glReadPixels(x,483-y,1,1,0x1908,0x1401,p)
    return list(p)[:3]
for mode in (0,1,2):
    for zoom in (0,1):
        g.glUniform1i(g.glGetUniformLocation(prog,b'previewMode'),mode)
        g.glUniform1i(g.glGetUniformLocation(prog,b'zoomed'),zoom)
        g.glClear(0x4000)
        g.glDrawArrays(5,0,4)
        assert pixel(100,300)!=[255]*3
        for y in [65,169]:
            assert (pixel(684,y)==[255]*3)==bool(mode)
        assert g.glGetError()==0
print("PASS: GL ES 2, both preview crops, full picture, controls and zoom")
glfw.terminate()
