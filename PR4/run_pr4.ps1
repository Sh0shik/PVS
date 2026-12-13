[CmdletBinding()]
param(
    [ValidateSet('All', 'Demo', 'Check', 'Bench')]
    [string]$Stage = 'All'
)

$ErrorActionPreference = 'Stop'
$culture = [System.Globalization.CultureInfo]::InvariantCulture
$source = Join-Path $PSScriptRoot '4PR.cpp'
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
    throw 'Put run_pr4.ps1 next to 4PR.cpp.'
}
$compiler = (Get-Command g++ -CommandType Application).Source
$resultRoot = Join-Path $PSScriptRoot 'pr4-results'
$resultDir = Join-Path $resultRoot (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
New-Item -ItemType Directory -Path $resultDir -Force | Out-Null
$exe = Join-Path $resultDir 'pr4.exe'
& $compiler '-std=c++17' '-O2' '-fopenmp' $source '-o' $exe
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }

function Invoke-Pr4([int[]]$Answers, [string]$Folder) {
    New-Item -ItemType Directory -Path $Folder -Force | Out-Null
    Push-Location -LiteralPath $Folder
    try {
        $log = @($Answers | & $exe)
        if ($LASTEXITCODE -ne 0) { throw "pr4.exe failed in $Folder" }
        $log | Set-Content -LiteralPath 'console.txt' -Encoding UTF8
        return $log
    }
    finally {
        Pop-Location
    }
}

function Read-Minimum([string[]]$Log) {
    $match = [regex]::Match(($Log -join "`n"), 'List minimum: ([^\r\n]+)')
    if (-not $match.Success) { throw 'Missing list minimum.' }
    return $match.Groups[1].Value
}

function Read-EvenElements([string]$Path, [int]$N, [int]$K) {
    $threads = @{}
    $records = @(foreach ($line in (Get-Content -LiteralPath $Path)) {
        if ($line -notmatch '^Thread (\d+), a\[(\d+)\] = (\S+)$') {
            throw "Invalid output line in $Path"
        }
        $thread = [int]$Matches[1]
        $index = [int]$Matches[2]
        $value = $Matches[3]
        if ($thread -ge $K) { throw "Unexpected thread number in $Path" }
        $threads[$thread] = $true
        [pscustomobject]@{ Index = $index; Value = $value }
    })
    if ($threads.Count -ne $K) { throw "Expected output from $K threads in $Path" }
    if ($records.Count -ne [math]::Ceiling($N / 2.0)) {
        throw "Wrong number of even indices in $Path"
    }
    $expectedIndex = 0
    foreach ($record in ($records | Sort-Object Index)) {
        if ($record.Index -ne $expectedIndex) { throw "Wrong index in $Path" }
        '{0}={1}' -f $record.Index, $record.Value
        $expectedIndex += 2
    }
}

function Get-MedianTime([int[]]$Answers, [string]$Folder) {
    $times = @(foreach ($trial in 1..3) {
        $log = Invoke-Pr4 -Answers $Answers -Folder $Folder
        $match = [regex]::Match(($log -join "`n"), 'Time: ([0-9]+\.[0-9]+) s')
        if (-not $match.Success) { throw 'Missing execution time.' }
        [double]::Parse($match.Groups[1].Value, $culture)
    })
    $ordered = @($times | Sort-Object)
    return $ordered[1]
}

if ($Stage -in @('All', 'Demo')) {
    Write-Host "`nSequential demo: N=13, g=4"
    Invoke-Pr4 -Answers @(1, 13, 4, 1, 1, 1) -Folder (Join-Path $resultDir 'demo-seq')
    Write-Host "`nParallel demo: N=13, g=4, k=6"
    Invoke-Pr4 -Answers @(2, 13, 4, 6, 1, 1, 1) -Folder (Join-Path $resultDir 'demo-par')
}

if ($Stage -in @('All', 'Check')) {
    $n = 40001
    $g = 4
    $k = 6
    $seq = Join-Path $resultDir 'check-seq'
    $par = Join-Path $resultDir 'check-par'
    $seqLog = Invoke-Pr4 -Answers @(1, $n, $g, 2, 2, 2) -Folder $seq
    $parLog = Invoke-Pr4 -Answers @(2, $n, $g, $k, 2, 2, 2) -Folder $par

    $seqEven = Read-EvenElements -Path (Join-Path $seq 'screen.txt') -N $n -K 1
    $parEven = Read-EvenElements -Path (Join-Path $par 'screen.txt') -N $n -K $k
    if (($seqEven -join "`n") -cne ($parEven -join "`n")) {
        throw 'Even elements differ between the two modes.'
    }
    foreach ($name in @('list.txt', 'histogram.txt')) {
        $seqText = Get-Content -Raw -LiteralPath (Join-Path $seq $name)
        $parText = Get-Content -Raw -LiteralPath (Join-Path $par $name)
        if ($seqText -cne $parText) { throw "$name differs between the two modes." }
    }

    $minimum = Read-Minimum -Log $seqLog
    if ($minimum -cne (Read-Minimum -Log $parLog)) { throw 'List minima differ.' }
    $listLines = @(Get-Content -LiteralPath (Join-Path $seq 'list.txt') | Select-Object -Skip 1)
    if ($listLines.Count -eq 1 -and $listLines[0] -eq 'List is empty.') {
        if ($minimum -ne 'list is empty.') { throw 'Wrong minimum for an empty list.' }
    }
    else {
        if ($listLines.Count -eq 0) { throw 'Missing list values.' }
        $previous = 1.0
        foreach ($line in $listLines) {
            $value = [double]::Parse($line, $culture)
            if ([math]::Abs($value) -ge 0.5 -or $value -gt $previous) {
                throw 'List violates the filter or descending order.'
            }
            $previous = $value
        }
        if ([double]::Parse($minimum, $culture) -ne $previous) { throw 'Wrong list minimum.' }
    }

    $counts = @(Get-Content -LiteralPath (Join-Path $seq 'histogram.txt') |
        Select-Object -Skip 1 | ForEach-Object {
            if ($_ -notmatch ' = (\d+)$') { throw 'Invalid histogram row.' }
            [int]$Matches[1]
        })
    $total = ($counts | Measure-Object -Sum).Sum
    if ($counts.Count -ne $g -or $total -ne $n) { throw 'Wrong histogram totals.' }

    $summary = @(
        "PASS: N=$n, g=$g, k=$k"
        "Parallel output contains all $k thread numbers."
        "Even elements match: $($seqEven.Count) lines, compared by index and value."
        'Lists match. Values satisfy |a[i]| < 0.5 and are in descending order.'
        "Minimum matches: $minimum"
        "Histograms match: $g intervals, total = $total."
    )
    $summary | Tee-Object -FilePath (Join-Path $resultDir 'check.txt')
}

if ($Stage -in @('All', 'Bench')) {
    $benchDir = Join-Path $resultDir 'bench'
    $g = 4
    Write-Host "`nBenchmark: 3 runs per configuration, median time in seconds."
    $table = @(foreach ($n in @(10000, 20000, 40000)) {
        $seqSeconds = Get-MedianTime -Answers @(1, $n, $g, 2, 0, 0) -Folder $benchDir
        foreach ($k in @(2, 4, 6)) {
            $parSeconds = Get-MedianTime -Answers @(2, $n, $g, $k, 2, 0, 0) -Folder $benchDir
            [pscustomobject]@{
                N = $n
                g = $g
                k = $k
                Seq_s = $seqSeconds
                Par_s = $parSeconds
                Speedup = [math]::Round($seqSeconds / $parSeconds, 3)
            }
        }
    })
    $table | Export-Csv -LiteralPath (Join-Path $resultDir 'timings.csv') -NoTypeInformation -Encoding UTF8
    $table | Format-Table -AutoSize
}

Write-Host "`nResults: $resultDir"
