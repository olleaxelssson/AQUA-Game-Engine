param([string]$Only) # One of the three kinds. None: all, at the same time.
$ErrorActionPreference='Stop'
if(!$Only){
    $all=foreach($kind in 'dxbc','glsl','spirv'){
        $p=Start-Process powershell -ArgumentList '-NoProfile','-File',"`"$PSCommandPath`"",$kind -NoNewWindow -PassThru
        $null=$p.Handle # Keeps the exit code.
        $p
    }
    $all|Wait-Process
    if($all|Where-Object ExitCode){throw 'Shaders failed to compile'}
    return
}
Push-Location $PSScriptRoot
try {
    foreach ($pair in @(@('dxbc','s_5_0'),@('glsl','330'),@('spirv','spirv'))) {
        $dir=$pair[0]
        if($dir -ne $Only){continue}
        New-Item $dir -ItemType Directory -Force | Out-Null
        foreach ($file in 'vs_lit','vs_predepth','vs_depth','fs_lit','fs_ground','fs_groundwet','fs_groundmaps','fs_groundmapswet','vs_screen','fs_bright','fs_down','fs_up','fs_tonemap','fs_fxaa','fs_prepass','fs_prepasscut','fs_litcut','fs_ssao','fs_blur','vs_sky','fs_sky','vs_falling','fs_falling','vs_particles','vs_cloud','fs_cloud','fs_particles','vs_sprite','fs_sprite','vs_bake','fs_bake','vs_impostor','fs_impostor','fs_farpass','fs_farlit','fs_copy','vs_many','vs_manyfade','fs_litfade','fs_plant','fs_plantfade','fs_prepassfade','vs_manydepth','vs_grass','vs_grassdepth','vs_skin','vs_skindepth','vs_manyfur','vs_skinfur','fs_fur','vs_water','fs_water','vs_breaker','fs_breaker','vs_decal','fs_decal','vs_edgebatch','fs_edgebatch','fs_same','fs_shafts','fs_dof','fs_adapt','fs_steady','fs_motion','fs_mist','fs_mistover','vs_moving','vs_movingskin','fs_moving','vs_river','fs_river','fs_glass','fs_ink','fs_under','fs_pane','fs_deepclouds','fs_sharp','fs_marked','fs_outline','fs_airover','cs_plants','cs_orders','cs_air','cs_airsum') {
            if($dir -eq 'dxbc' -and $file -in 'fs_plant','fs_plantfade'){continue}
            $type=if($file.StartsWith('vs')){'vertex'}elseif($file.StartsWith('cs')){'compute'}else{'fragment'}
            $profile_=if($type -eq 'compute' -and $dir -eq 'glsl'){'430'}else{$pair[1]}
            foreach($try in 1..5){ # Another program, such as a virus scanner, can hold the file for a moment.
                $said=& ../../build/bgfx.cmake/bin/shaderc.exe -f "$file.sc" -o "$dir/$file.bin" --type $type --platform windows -p $profile_ -i ../../ThirdParty/bgfx/src --varyingdef varying.def.sc
                if(!$LASTEXITCODE -or "$said" -notmatch 'Unable to open output file'){break}
                Start-Sleep -Milliseconds 200
            }
            $said
            if($LASTEXITCODE){throw "Failed to compile $file for $dir"}
        }
    }
} finally {Pop-Location}
