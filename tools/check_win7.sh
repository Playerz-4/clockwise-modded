#!/bin/sh
# Does this .exe only ask for things that Windows 7 has? One missing function and it does not even start there.
D=$(command -v x86_64-w64-mingw32-objdump || command -v objdump)
"$D" -p "$1" > "$1.imports" || exit 1
BAD=$(grep -iE "DLL Name: (api-ms|ext-ms|ucrtbase|shcore|bcryptprimitives|combase)|[[:space:]](GetDpiFor|SetProcessDpi|SetThreadDpi|GetThreadDpi|AdjustWindowRectExForDpi|GetSystemMetricsForDpi|SystemParametersInfoForDpi|LogicalToPhysicalPointForPerMonitorDPI|GetSystemTimePrecise|WaitOnAddress|WakeByAddress|GetPointer|SetWindowDisplayAffinityEx|CreateFile2|InitializeTouchInjection|InjectTouch|GetCurrentThreadStackLimits|SetThreadDescription|PathCch|CompareObjectHandles)" "$1.imports")
rm -f "$1.imports"
[ -z "$BAD" ] && { echo "$1: fine for Windows 7"; exit 0; }
echo "$1 would not start on Windows 7:"; echo "$BAD"; exit 1
