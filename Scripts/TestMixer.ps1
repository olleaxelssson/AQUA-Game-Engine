# The window Mixer: a slider before playing, and one while the game plays, which stays after Stop. Music in layers plays, and the meters move.
. "$PSScriptRoot/Testing.ps1"
Invoke-Aqua mixer -Commands 'spawn box','rename Tune','component Music','component MusicLayer file Runtime/assets/chime.mp3 change 0' -Clicks 'tools|mixer|slide:Effects dull|Play|slide:Music volume|-|-|-|-|Play' -Then 150,'save' -Frame 170
# The object Mixer cannot be seen. Bus 0 changed before playing, and bus 1 while playing.
Assert-File "$root/Studio.level" '^"Mixer" ""','SoundBus \d+ bus 0 .*dull 0\.[89]','SoundBus \d+ bus 1 .*volume 0\.[45]'
'Mixer checks passed'
