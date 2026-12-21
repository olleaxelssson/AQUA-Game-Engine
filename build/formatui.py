from pathlib import Path
import subprocess
exe="build/ui-format/clang_format/data/bin/clang-format.exe"
def fmt(text):
 return subprocess.check_output([exe,'-style={BasedOnStyle: LLVM, IndentWidth: 4, ColumnLimit: 118, SortIncludes: Never, PointerAlignment: Left, AllowShortFunctionsOnASingleLine: InlineOnly}'],input=text.encode()).decode().replace('\r\n','\n')
p=Path("Studio/workspace.inl")
p.write_text(fmt("struct Editor {\n"+p.read_text()+"\n};\n").split('{\n',1)[1].rsplit('};',1)[0])
for f,ranges in [('Studio/main.cpp',[('    void hubScreen()', '    void markSaved('),('    bool issuesOnly','    void changed('),('    int rowsShown','    void inspector('),('        workspaceBars();','        // An asset dragged')]),('Studio/check.hpp',[('        key(294','    void verify')])]:
 p=Path(f)
 s=p.read_text()
 for start,end in ranges:
  a=s.index(start);b=s.index(end,a)
  inside=start.startswith('        ')
  chunk=fmt('struct Editor {\n'+('void update(){\n' if inside else '')+s[a:b]+('}\n' if inside and 'key(294' not in start else '')+'};\n')
  s=s[:a]+'\n'.join(chunk.splitlines()[2 if inside else 1:-2 if inside and 'key(294' not in start else -1])+'\n'+s[b:]
 p.write_text(s)

