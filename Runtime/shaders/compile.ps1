$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    foreach ($pair in @(@('dxbc','s_5_0'),@('glsl','330'),@('spirv','spirv'))) {
        $dir=$pair[0]
        New-Item $dir -ItemType Directory -Force | Out-Null
        foreach ($file in 'vs_lit','vs_depth','fs_lit','fs_ground','vs_screen','fs_bright','fs_down','fs_up','fs_tonemap','fs_fxaa','fs_prepass','fs_prepasscut','fs_litcut','fs_ssao','fs_blur','vs_sky','fs_sky','vs_falling','fs_falling','vs_particles','fs_particles','vs_sprite','fs_sprite','vs_bake','fs_bake','vs_impostor','fs_impostor','fs_farpass','fs_farlit','fs_copy','vs_many','vs_manyfade','fs_litfade','fs_prepassfade','vs_manydepth','vs_grass','vs_grassdepth','vs_skin','vs_skindepth','vs_water','fs_water','vs_decal','fs_decal','fs_same','fs_shafts','fs_dof','fs_adapt','fs_steady','fs_motion','fs_mist','fs_mistover','vs_moving','vs_movingskin','fs_moving','vs_river','fs_river','fs_glass','fs_ink','fs_under','fs_pane') {
            $type=if($file.StartsWith('vs')){'vertex'}else{'fragment'}
            & ../../build/bgfx.cmake/bin/shaderc.exe -f "$file.sc" -o "$dir/$file.bin" --type $type --platform windows -p $pair[1] -i ../../ThirdParty/bgfx/src --varyingdef varying.def.sc
            if($LASTEXITCODE){throw "Failed to compile $file for $dir"}
        }
    }
} finally {Pop-Location}
