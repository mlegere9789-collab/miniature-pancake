# Run the AutoCAD corpus through the core console (needs AutoCAD installed; edit $acad). Writes golden jsonl.
param([string]$Acad = "C:\Program Files\Autodesk\AutoCAD 2026", [string]$Out = ".\golden\autocad-run.jsonl")
$env:D8_CASES = (Resolve-Path .\cases.jsonl); $env:D8_OUT = $Out
dotnet build .\D8Observer\D8Observer.csproj -c Release -o .\bin -p:AcadDir="$Acad"
@("NETLOAD", (Resolve-Path .\bin\D8Observer.dll), "D8RUN", "QUIT", "Y") | Set-Content .\run.scr -Encoding ascii
& "$Acad\accoreconsole.exe" /s (Resolve-Path .\run.scr) /l en-US
