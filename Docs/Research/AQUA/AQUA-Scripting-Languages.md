# AQUA Research Report 10: Adding a Second Language to AQUA

## Short answer
**Another language will almost never make the game run faster than C++.** Studios like Rockstar add a scripting language to speed up **development**, not the game itself. It gives them quick iteration, a safe sandbox for mission logic, designer-friendly syntax, hot reload and modding. Speed at runtime comes from keeping hot loops in C++, from data-oriented layouts, from SIMD and from GPU compute.

AQUA already has the feature most studios add a scripting language for: **hot-reloadable C++ gameplay scripts**. Studio builds `GameScripts.dll` and reloads it during play, variables named in `inspect` survive the reload, and exported games link the scripts straight into `Player.exe`. This runs at native speed, so keep it.

## What shipped games do
| Game / engine | Language | Why | Source quality |
|---|---|---|---|
| GTA V / RDR2 (RAGE) | Proprietary scripts compiled to `.ysc` bytecode and run on a script VM | Missions, world logic, and many small scripts that can be suspended | **Nothing official from Rockstar.** All we know comes from community reverse engineering (the SC-CL compiler, GTAForums, the hackery.site write-up). |
| It Takes Two, Split Fiction (Hazelight) | AngelScript inside Unreal (UnrealEngine-Angelscript) | Most gameplay code, with hot reload and no C++ rebuilds | Public: angelscript.hazelight.se |
| Roblox | Luau (typed Lua) | Sandboxed user code at large scale | MIT licence, open source since 2021 |
| MS Flight Simulator | Add-ons written as WASM | Safe third-party code, compiled ahead of time to native code, not interpreted | Official SDK docs |
| EVE Online | Stackless Python, later Python 3 | Server and client logic | Talks and interviews from CCP |
| Unity | C# plus **Burst** (an LLVM-compiled C# subset) | Burst exists because plain C# was too slow for hot code. Unity reports 10–100× speedups over Mono in some cases. | Unity docs and engineering blogs |
| Valve Source 2 | Squirrel / Lua (VScript) | Level and mode scripting | Public |

The pattern: **the engine and hot systems stay native**. The scripting language handles orchestration, such as missions, triggers, dialogue, UI flow and mods. Whenever a scripting language got too slow for real work, studios built a compiler back to native code (Burst, MSFS WASM to DLLs).

## Options for AQUA
| Option | Licence | Runtime speed vs C++ | Embedding effort | Hot reload | Sandboxed | Notes |
|---|---|---|---|---|---|---|
| **Current C++ DLL scripts** | yours | 1× | already done | yes | no | Best speed. A crash in a script takes down Studio. |
| **Luau** | MIT | interpreted, much slower than C++ but one of the fastest interpreters | small C++ library | yes | **yes** | Gradual typing, good tooling, built-in coroutines suit missions. |
| **AngelScript** | zlib | interpreted (a JIT is available from a third party) | moderate; binding is verbose | yes | partial | Syntax close to C++, proven at Hazelight. |
| LuaJIT | MIT | fastest of the Lua family where the JIT works | small | yes | partial | Development has slowed; JIT restrictions on consoles. |
| Lua 5.4 | MIT | slower than LuaJIT/Luau | tiny | yes | partial | Simplest to embed. |
| C# (.NET hosting / NativeAOT) | MIT | JIT speed is good | large runtime; GC pauses to manage | limited | no | Familiar to Unity developers, but a heavy dependency. |
| WASM (wasmtime / wasm3) | Apache 2.0 / MIT | near native with AOT, slow with an interpreter | moderate | yes | **yes** | Good for mods in any language. More tooling work. |
| Squirrel, Wren, QuickJS | MIT | interpreted | small | yes | partial | Fine, but smaller ecosystems. |
| Rust through a C ABI | MIT/Apache | 1× | moderate (FFI layer) | via DLL | no | Adds safety, not speed; two toolchains for one person. |
| **ISPC** | BSD-3 | **faster** than scalar C++ on SIMD-friendly loops | small: compile `.ispc` to `.obj` | no | n/a | This one really does make code faster. |
| **HLSL compute** | n/a | **much faster** for massively parallel work | you already ship shaders | shader reload | n/a | Use for particles, crowds, culling and cloth. |

All the licences in this table fit `Docs/Borrowed-code.md` (MIT, zlib, BSD and Apache, each with its notice).

## If your goal is "faster games" at runtime
1. **Profile first** (Tracy / PIX). Your own docs show Forest is GPU-bound and the 25,600-box scene is CPU-bound. Changing the language fixes neither.
2. **Data-oriented C++:** use SoA arrays for agents, bodies and animation, and batch updates. Report 8 already gets 1,000 agents down to about 92 updates per step.
3. **ISPC** for wide math, such as animation blending, skinning on the CPU, visibility tests and the fighter step (4.4 ms for 200).
4. **Compute shaders** for anything with thousands of items.
5. **Jobs:** the 3-thread mutex deque will limit scaling before the language does.

## If your goal is "faster to make games"
Recommended setup, in order:
1. **Keep the C++ DLL scripts** as the main gameplay layer. Make them safer:
   - Catch SEH exceptions around script calls in Studio, so a crashing script stops play mode without closing the editor.
   - Use a versioned script API header.
2. **Optional: add Luau** only for **missions, level events, dialogue and mods**. This is the GTA-style layer. Keep its scope small for one person:
   - A thin binding to a small set of functions: spawn, move-to, play animation, wait, trigger, dialogue, and reading and writing a blackboard.
   - **Coroutines** so a mission reads top to bottom: `walkTo(npc, door); wait(2); say(npc, "line_04")`.
   - **A budget per frame** (for example 0.5 ms) using Luau's interrupt callback. Scripts yield and resume next frame.
   - Scripts never touch hot loops. They give orders to C++ systems and never iterate over thousands of entities.
3. Choose **AngelScript** instead of Luau if you want script syntax that looks like C++. Don't add both.

### Warning for a solo developer
A second language means bindings, a debugger story, documentation, and the same logic split across two places. With 299 C++ scripts already hot-reloading, **I wouldn't add a scripting language before the first milestone** (walk, climb, cover, streaming). Add Luau when you actually write missions or want modding.

## Sketch: minimal Luau mission binding (not compiled or tested)
```cpp
// Assumes Luau's VM/Compiler libraries (lua.h, lualib.h, luacode.h).
static int l_wait(lua_State* L) {
    auto* m = static_cast<Mission*>(lua_touserdata(L, lua_upvalueindex(1)));
    m->wakeAt = m->time + luaL_checknumber(L, 1);
    return lua_yield(L, 0);                      // resume later from C++
}
void Mission::tick(double now) {                 // called by the mission system
    time = now;
    if (now < wakeAt || done) return;
    int status = lua_resume(thread, nullptr, 0);
    done = (status != LUA_YIELD);                // finished or errored -> log
}
```
Compile the source with `luau_compile`, load it with `luau_load`, and run each mission on its own `lua_newthread`. Use the interrupt callback to enforce the budget per frame.

## Sources
- Hazelight UnrealEngine-Angelscript: https://angelscript.hazelight.se/
- Luau: https://github.com/luau-lang/luau
- ISPC: https://github.com/ispc/ispc
- MSFS WebAssembly: docs.flightsimulator.com (the SDK's WebAssembly page)
- Unity Burst: Unity manual; Sebastian Schöner's blog on Burst
- GTA .ysc: community sources only (the SC-CL compiler on GitHub, GTAForums, hackery.site). No official documentation.
