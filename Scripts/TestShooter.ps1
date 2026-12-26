# Makes a shooter in the hub and plays it with the mouse and keys.
. "$PSScriptRoot/Testing.ps1"
Invoke-Aqua editor '--ui-test --hub --fps-check' -Frame 290
Assert-File "$root/fps.log" '^saved$','^upload$','^elimination$','^sidearm$','^timeout$','^defeat$','^110 0 24 -14 ','^130 1 22 -14 ','^160 1 22 -11','^170 .* 1$','^190 .* 0$','^270 1 24 -11','^exit 0$',
    '^170 (.*)\n(.*\n)*180 \1$' # Pause, from 170 to 180, holds the match.
'Breakwater creation, save, deploy, movement, shooting, reload, pause, clean exit and round simulation checks passed'
