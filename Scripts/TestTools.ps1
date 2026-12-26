# Tools of your own: loads them from the scripts file, presses their buttons with the mouse and with a command, and undoes the change in one step.
# A tool that throws stops alone. The command new_tool makes a file. The build here is a stand-in with two of the tools and one with a fault.
. "$PSScriptRoot/Testing.ps1"
New-Item "$root/GameScripts/Tools","$root/build" -ItemType Directory -Force | Out-Null
@'
#include <engine/tool.hpp>
#include <stdexcept>
using namespace engine;
namespace {
struct Code : Tool {
    float up = 0;
    void draw(ToolWindow& window) override {
        if (window.number("Up", up, -100, 100)) {
            Level next = window.level();
            next.objects.back().transform.position.y = up;
            window.change(std::move(next), "Height");
        }
        if (window.button("Fail"))
            throw std::runtime_error("made to fail");
    }
};
ToolScript tool({"Faulty", "", makeTool<Code>});
}
'@ | Set-Content "$root/FaultyTool.cpp" -Encoding ascii
$tools="$EngineRoot/GameScripts/Tools"
Build-Scripts "$root/build/GameScripts.dll" "$root/FaultyTool.cpp","$tools/RenameManyTool.cpp","$tools/RingOfCopiesTool.cpp"
# Six copies with the mouse, back in one step and again. Then a number that the mouse drags: one step. Then the fault, and the ring still works.
Invoke-Aqua tools -Commands 'spawn box','rename Post','save' -Clicks 'tools|own tools|own Ring of copies|tool Make the ring|Undo|tools|own tools|own Faulty|slide:tool Up|tool Fail' `
    -Then 130,'save','tool "Ring of copies" "Make the ring"','tool "Rename many" "No such button"','new_tool "Paint trees"' -Frame 190
$log="$root/Studio.log"
Assert-File $log 'Faulty stopped: made to fail'
Assert-File "$root/GameScripts/Tools/PaintTreesTool.cpp" 'ToolScript tool\(\{"Paint trees",'
if(@(Select-String 'Ring of copies: 8 copies' $log).Count -ne 2){throw 'The command did not press the button'}
$posts=@(Get-Content "$root/Studio.level" | Where-Object {$_ -match '^"Post'})
if($posts.Count -ne 1){throw "Undo did not take the ring back in one step: $($posts.Count) posts"}
if([float]($posts[0] -split ' ')[4] -le 0){throw "The number did not move the post: $($posts[0])"}
'Tool checks passed: buttons, one step of undo, a fault, a new file'
