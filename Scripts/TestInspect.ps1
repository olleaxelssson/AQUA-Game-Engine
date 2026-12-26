# The values of a script while it plays: the Inspector shows them, a command changes one, a stop holds the time at the step in which
# a value passes its limit, and the costs name the component types.
. "$PSScriptRoot/Testing.ps1"
Write-Game "$root/Game" (Format-Object Top '0 1 0' -Body 1),(Format-Object Ball '3 60 0' -Body 2) "COMPONENTS 1`n0 Spin 0"
$commands='stop when speed of Ball > 5','play','step 300','select Top','values','values angle 1','values','stop never','costs 60','stop when angle of Top > 3','stop list','stop when speed of Nobody > 1'
Invoke-Aqua inspect -Game "$root/Game" -Commands $commands -Clicks '-|curve angle|-|stop below|-|add stop|-|-|-|-' -Then 120,'stop list'
Assert-File "$root/inspect/Studio.log" 'Stopped: speed of Ball > 5: it is 5\.\d+ in step 6\d','Spin angle = 0\.\d+','Spin angle = 1\s','No object is named Nobody','Spin x 1: 0\.\d+ ms','Stop when angle of Top > 3','Stop when angle of Top < 1'
'Inspect passed'
