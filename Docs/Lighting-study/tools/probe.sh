# probe.sh <name> <base|out> : builds tools/<name>.cpp against the old or the new engine with the flags of DetailTests.
cd /d/Github/Engine/build/lighting
python - "$1" "$2" <<'P'
import re,sys
name,side=sys.argv[1:]
n=open('out/build.ninja').read().split('\n'); B='D:/Github/Engine/build/lighting'
def get(pat,keys):
    i=next(k for k,l in enumerate(n) if re.match(pat,l)); r=[]
    for l in n[i+1:i+9]:
        m=re.match(r'  (\w+) = (.*)',l)
        if m and m[1] in keys: r.append(m[2])
    return ' '.join(r)
f=get(r'build .*DetailTests\.dir.*detail\.cpp\.obj:',('DEFINES','FLAGS','INCLUDES')); L=get(r'build Runtime\\DetailTests\.exe:',('LINK_LIBRARIES',))
if side=='base':
    f=f.replace('build\\lighting\\work\\Runtime\\include','build\\lighting\\base\\Runtime\\include').replace('build/lighting/work/Runtime/include','build/lighting/base/Runtime/include')
    L=re.sub(r'Runtime\\EngineRuntime\.lib',B.replace('/','\\\\')+r'\\base\\EngineRuntime.lib',L)
W='base' if side=='base' else 'work'
open(f'{side}_{name}.cmd','w').write(f'''@echo off
call "C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul
cd /d "{B}/out"
cl /nologo {f} {"" if side=="base" else "/DAFTER"} /I{B}/{W}/Runtime/tests /I{B}/work/Runtime/tests "{B}/tools/{name}.cpp" /Fo"{B}/{side}_{name}.obj" /Fe"{B}/{side}_{name}.exe" /link {L}
''')
P
MSYS_NO_PATHCONV=1 cmd.exe /c "D:\\Github\\Engine\\build\\lighting\\$2_$1.cmd" > p_$2_$1.log 2>&1; echo "$2 $1 $?"; grep -E "error|LNK" p_$2_$1.log | head
