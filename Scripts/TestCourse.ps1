# Makes a time trial in the hub and plays it: a crash, a retry, a pause and the finish.
. "$PSScriptRoot/Testing.ps1"
Invoke-Aqua editor '--ui-test --hub --course-check' -Frame 938
Assert-File "$root/course.log" '^100 0 0 ','^270 2 1 ','^310 1 0 ','^900 3 6 ','^330 (.*)\n(.*\n)*340 \1$' # Pause, from 330 to 340, holds the marble.
if((Get-Content "$root/course-return.log") -ne '12 0 0'){throw 'Expected Arcade handling, initial position and a clean scene'}
'Course creation, handling, save, collision, retry, pause, six pickups, finish and exit passed'
