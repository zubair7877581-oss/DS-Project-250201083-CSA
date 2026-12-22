# Generates crisp SVG benchmark plots directly from benchmarks/benchmark_results.csv
# No Python/matplotlib required — pure PowerShell reading exact measured values.

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
$csvPath  = Join-Path $repoRoot "benchmarks\benchmark_results.csv"
$outDir   = Join-Path $repoRoot "benchmarks"

$rows = Import-Csv $csvPath

$colors = @{
    "SortedArray" = "#DC2626" # Crimson red
    "AVLTree"     = "#2563EB" # Royal blue
    "SkipList"    = "#059669" # Emerald green
}
$labels = @{
    "SortedArray" = "Sorted Array"
    "AVLTree"     = "AVL Tree"
    "SkipList"    = "Skip List"
}

function Esc($s) {
    return [System.Security.SecurityElement]::Escape([string]$s)
}

function NiceMax($val) {
    if ($val -le 0) { return 10 }
    $exp = [math]::Floor([math]::Log10($val))
    $mag = [math]::Pow(10, $exp)
    $norm = $val / $mag
    if ($norm -le 1) { return 1 * $mag }
    if ($norm -le 2) { return 2 * $mag }
    if ($norm -le 2.5) { return 2.5 * $mag }
    if ($norm -le 5) { return 5 * $mag }
    return 10 * $mag
}

function New-LineChartSvg {
    param(
        [string]$Title,
        [string]$Subtitle,
        [string]$YLabel,
        [string]$Pattern,
        [string]$MetricCol,
        [string]$OutPath,
        [string]$FormatStr = "0.##"
    )
    $w = 760; $h = 370
    $ml = 78; $mr = 30; $mt = 68; $mb = 62
    $pw = $w - $ml - $mr
    $ph = $h - $mt - $mb

    $sizes = @(10000, 25000, 50000, 100000)
    $structs = @("SortedArray", "AVLTree", "SkipList")

    $maxVal = 0.0
    foreach ($r in $rows) {
        if ($r.pattern -eq $Pattern) {
            $v = [double]$r.$MetricCol
            if ($v -gt $maxVal) { $maxVal = $v }
        }
    }
    $yMax = NiceMax ($maxVal * 1.08)

    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine("<svg xmlns='http://www.w3.org/2000/svg' width='$w' height='$h' viewBox='0 0 $w $h' font-family='Segoe UI, Arial, sans-serif'>")
    [void]$sb.AppendLine("<rect width='$w' height='$h' fill='#FFFFFF' rx='8' stroke='#E2E8F0'/>")
    [void]$sb.AppendLine("<text x='$([int]($w/2))' y='28' text-anchor='middle' font-size='16' font-weight='700' fill='#0F172A'>$(Esc $Title)</text>")
    [void]$sb.AppendLine("<text x='$([int]($w/2))' y='47' text-anchor='middle' font-size='12' fill='#475569'>$(Esc $Subtitle)</text>")

    # Horizontal gridlines (5 ticks)
    for ($i = 0; $i -le 5; $i++) {
        $frac = $i / 5.0
        $y = $mt + $ph - ($frac * $ph)
        $tickVal = ($yMax * $frac).ToString($FormatStr)
        [void]$sb.AppendLine("<line x1='$ml' y1='$([math]::Round($y,1))' x2='$($ml+$pw)' y2='$([math]::Round($y,1))' stroke='#E2E8F0' stroke-width='1'/>")
        [void]$sb.AppendLine("<text x='$($ml-10)' y='$([math]::Round($y+4,1))' text-anchor='end' font-size='11' fill='#475569'>$tickVal</text>")
    }

    # Axes
    [void]$sb.AppendLine("<line x1='$ml' y1='$mt' x2='$ml' y2='$($mt+$ph)' stroke='#64748B' stroke-width='1.5'/>")
    [void]$sb.AppendLine("<line x1='$ml' y1='$($mt+$ph)' x2='$($ml+$pw)' y2='$($mt+$ph)' stroke='#64748B' stroke-width='1.5'/>")

    # X ticks (evenly spaced categories for clarity: 10k, 25k, 50k, 100k)
    $xPos = @{}
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $x = $ml + ($pw * ($sizes[$i] - 10000.0) / 90000.0)
        $xPos[$sizes[$i]] = $x
        $lbl = "$([int]($sizes[$i]/1000))k"
        [void]$sb.AppendLine("<line x1='$([math]::Round($x,1))' y1='$($mt+$ph)' x2='$([math]::Round($x,1))' y2='$($mt+$ph+5)' stroke='#64748B'/>")
        [void]$sb.AppendLine("<text x='$([math]::Round($x,1))' y='$($mt+$ph+20)' text-anchor='middle' font-size='11' fill='#334155'>$lbl</text>")
    }

    # Axis titles
    [void]$sb.AppendLine("<text x='$([int]($ml+$pw/2))' y='$($h-18)' text-anchor='middle' font-size='12' font-weight='600' fill='#1E293B'>Input Size N (Orders)</text>")
    $yc = [int]($mt + $ph / 2)
    [void]$sb.AppendLine("<text x='20' y='$yc' text-anchor='middle' font-size='12' font-weight='600' fill='#1E293B' transform='rotate(-90 20 $yc)'>$(Esc $YLabel)</text>")

    # Plot series
    foreach ($s in $structs) {
        $pts = @()
        $col = $colors[$s]
        foreach ($sz in $sizes) {
            $match = $rows | Where-Object { $_.pattern -eq $Pattern -and [int]$_.N -eq $sz -and $_.structure -eq $s } | Select-Object -First 1
            $val = [double]$match.$MetricCol
            $x = $xPos[$sz]
            $y = $mt + $ph - (($val / $yMax) * $ph)
            $pts += "$([math]::Round($x,1)),$([math]::Round($y,1))"
        }
        $poly = $pts -join " "
        [void]$sb.AppendLine("<polyline fill='none' stroke='$col' stroke-width='2.6' points='$poly'/>")
        foreach ($sz in $sizes) {
            $match = $rows | Where-Object { $_.pattern -eq $Pattern -and [int]$_.N -eq $sz -and $_.structure -eq $s } | Select-Object -First 1
            $val = [double]$match.$MetricCol
            $x = $xPos[$sz]
            $y = $mt + $ph - (($val / $yMax) * $ph)
            [void]$sb.AppendLine("<circle cx='$([math]::Round($x,1))' cy='$([math]::Round($y,1))' r='4.2' fill='$col' stroke='#FFFFFF' stroke-width='1.5'/>")
            if ($sz -eq 100000) {
                $tx = [math]::Round($x - 6, 1)
                $ty = [math]::Round($y - 8, 1)
                if ($MetricCol -eq "load_ms" -and $Pattern -eq "descending" -and $s -eq "AVLTree") { $ty = [math]::Round($y - 6, 1); $tx = [math]::Round($x - 10, 1) }
                if ($MetricCol -eq "load_ms" -and $Pattern -eq "descending" -and $s -eq "SkipList") { $ty = [math]::Round($y - 20, 1); $tx = [math]::Round($x - 10, 1) }
                [void]$sb.AppendLine("<text x='$tx' y='$ty' text-anchor='end' font-size='10.5' font-weight='700' fill='$col'>$($val.ToString($FormatStr))</text>")
            }
        }
    }

    # Legend (top-left inside plot area)
    $lx = $ml + 18; $ly = $mt + 12
    [void]$sb.AppendLine("<rect x='$lx' y='$ly' width='132' height='66' rx='6' fill='#F8FAFC' stroke='#CBD5E1'/>")
    $idx = 0
    foreach ($s in $structs) {
        $iy = $ly + 18 + $idx * 19
        [void]$sb.AppendLine("<line x1='$($lx+10)' y1='$($iy-4)' x2='$($lx+30)' y2='$($iy-4)' stroke='$($colors[$s])' stroke-width='2.6'/>")
        [void]$sb.AppendLine("<circle cx='$($lx+20)' cy='$($iy-4)' r='3.2' fill='$($colors[$s])'/>")
        [void]$sb.AppendLine("<text x='$($lx+38)' y='$iy' font-size='11.5' fill='#1E293B'>$(Esc $labels[$s])</text>")
        $idx++
    }

    [void]$sb.AppendLine("</svg>")
    [System.IO.File]::WriteAllText($OutPath, $sb.ToString(), [System.Text.Encoding]::UTF8)
}

function New-GroupedBarSvg {
    param(
        [string]$Title,
        [string]$Subtitle,
        [string]$YLabel,
        [string[]]$Categories,
        [string[]]$CatLabels,
        [scriptblock]$ValueFn,
        [string]$OutPath,
        [string]$FormatStr = "0.#"
    )
    $w = 760; $h = 370
    $ml = 78; $mr = 26; $mt = 68; $mb = 64
    $pw = $w - $ml - $mr
    $ph = $h - $mt - $mb
    $structs = @("SortedArray", "AVLTree", "SkipList")

    $maxVal = 0.0
    foreach ($c in $Categories) {
        foreach ($s in $structs) {
            $v = [double](& $ValueFn $c $s)
            if ($v -gt $maxVal) { $maxVal = $v }
        }
    }
    $yMax = NiceMax ($maxVal * 1.12)

    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine("<svg xmlns='http://www.w3.org/2000/svg' width='$w' height='$h' viewBox='0 0 $w $h' font-family='Segoe UI, Arial, sans-serif'>")
    [void]$sb.AppendLine("<rect width='$w' height='$h' fill='#FFFFFF' rx='8' stroke='#E2E8F0'/>")
    [void]$sb.AppendLine("<text x='$([int]($w/2))' y='28' text-anchor='middle' font-size='16' font-weight='700' fill='#0F172A'>$(Esc $Title)</text>")
    [void]$sb.AppendLine("<text x='$([int]($w/2))' y='47' text-anchor='middle' font-size='12' fill='#475569'>$(Esc $Subtitle)</text>")

    for ($i = 0; $i -le 5; $i++) {
        $frac = $i / 5.0
        $y = $mt + $ph - ($frac * $ph)
        $tickVal = ($yMax * $frac).ToString($FormatStr)
        [void]$sb.AppendLine("<line x1='$ml' y1='$([math]::Round($y,1))' x2='$($ml+$pw)' y2='$([math]::Round($y,1))' stroke='#E2E8F0' stroke-width='1'/>")
        [void]$sb.AppendLine("<text x='$($ml-10)' y='$([math]::Round($y+4,1))' text-anchor='end' font-size='11' fill='#475569'>$tickVal</text>")
    }

    [void]$sb.AppendLine("<line x1='$ml' y1='$mt' x2='$ml' y2='$($mt+$ph)' stroke='#64748B' stroke-width='1.5'/>")
    [void]$sb.AppendLine("<line x1='$ml' y1='$($mt+$ph)' x2='$($ml+$pw)' y2='$($mt+$ph)' stroke='#64748B' stroke-width='1.5'/>")

    $groupW = $pw / $Categories.Count
    $barW = [math]::Min(36, ($groupW * 0.72) / 3.0)
    $totalGroupBarsW = $barW * 3 + 8

    for ($ci = 0; $ci -lt $Categories.Count; $ci++) {
        $cat = $Categories[$ci]
        $gx = $ml + $ci * $groupW + ($groupW - $totalGroupBarsW) / 2.0
        for ($si = 0; $si -lt $structs.Count; $si++) {
            $s = $structs[$si]
            $val = [double](& $ValueFn $cat $s)
            $bh = ($val / $yMax) * $ph
            $bx = $gx + $si * ($barW + 4)
            $by = $mt + $ph - $bh
            [void]$sb.AppendLine("<rect x='$([math]::Round($bx,1))' y='$([math]::Round($by,1))' width='$([math]::Round($barW,1))' height='$([math]::Round($bh,1))' fill='$($colors[$s])' rx='2'/>")
            [void]$sb.AppendLine("<text x='$([math]::Round($bx+$barW/2,1))' y='$([math]::Round($by-4,1))' text-anchor='middle' font-size='9.5' font-weight='600' fill='#1E293B'>$($val.ToString($FormatStr))</text>")
        }
        $cx = $ml + ($ci + 0.5) * $groupW
        [void]$sb.AppendLine("<text x='$([math]::Round($cx,1))' y='$($mt+$ph+20)' text-anchor='middle' font-size='11.5' font-weight='600' fill='#334155'>$(Esc $CatLabels[$ci])</text>")
    }

    $yc = [int]($mt + $ph / 2)
    [void]$sb.AppendLine("<text x='20' y='$yc' text-anchor='middle' font-size='12' font-weight='600' fill='#1E293B' transform='rotate(-90 20 $yc)'>$(Esc $YLabel)</text>")

    # Legend centered at bottom
    $legY = $h - 20
    $legStart = [int]($w / 2 - 175)
    for ($si = 0; $si -lt $structs.Count; $si++) {
        $s = $structs[$si]
        $lx = $legStart + $si * 125
        [void]$sb.AppendLine("<rect x='$lx' y='$($legY-10)' width='12' height='12' fill='$($colors[$s])' rx='2'/>")
        [void]$sb.AppendLine("<text x='$($lx+18)' y='$legY' font-size='11.5' fill='#1E293B'>$(Esc $labels[$s])</text>")
    }

    [void]$sb.AppendLine("</svg>")
    [System.IO.File]::WriteAllText($OutPath, $sb.ToString(), [System.Text.Encoding]::UTF8)
}

# Plot 1: Descending Load Scaling (Worst-Case O(N^2) vs O(N log N))
New-LineChartSvg `
    -Title "Load Time Scaling - Descending Pattern (Worst Case)" `
    -Subtitle "10,000 to 100,000 orders | Sorted Array shifts O(P) per insert via memmove" `
    -YLabel "Execution Time (ms)" `
    -Pattern "descending" `
    -MetricCol "load_ms" `
    -FormatStr "0.#" `
    -OutPath (Join-Path $outDir "plot_load_descending.svg")

# Plot 2: Mixed 20k Operations at N = 100k across all 4 patterns
New-GroupedBarSvg `
    -Title "20,000 Mixed Operations Time at N = 100,000" `
    -Subtitle "40% ADD, 25% CANCEL, 25% LOOKUP, 10% RANGE | Lower is better" `
    -YLabel "Execution Time (ms)" `
    -Categories @("uniform", "ascending", "descending", "clustered") `
    -CatLabels  @("Uniform (90.6k lvls)", "Ascending (84.8k lvls)", "Descending (84.8k lvls)", "Clustered (3.1k lvls)") `
    -ValueFn { param($cat, $s) ($rows | Where-Object { $_.pattern -eq $cat -and [int]$_.N -eq 100000 -and $_.structure -eq $s } | Select-Object -First 1).mixed_20k_ms } `
    -FormatStr "0.#" `
    -OutPath (Join-Path $outDir "plot_mixed_100k.svg")

# Plot 3: Isolated Per-Operation Breakdown (Uniform, N = 100k)
New-GroupedBarSvg `
    -Title "Per-Operation Breakdown (Uniform, N = 100,000)" `
    -Subtitle "Sorted Array suffers on writes (Add/Cancel) but dominates cache-friendly Range scans" `
    -YLabel "Execution Time (ms)" `
    -Categories @("add_ops_ms", "cancel_ops_ms", "lookup_ops_ms", "range_ops_ms") `
    -CatLabels  @("Add (~8k ops)", "Cancel (~5k ops)", "Lookup (~5k ops)", "Range (~2k ops)") `
    -ValueFn { param($cat, $s) ($rows | Where-Object { $_.pattern -eq "uniform" -and [int]$_.N -eq 100000 -and $_.structure -eq $s } | Select-Object -First 1).$cat } `
    -FormatStr "0.#" `
    -OutPath (Join-Path $outDir "plot_ops_uniform_100k.svg")

# Plot 4: Peak Memory Scaling (Uniform Pattern)
New-LineChartSvg `
    -Title "Peak Memory Footprint Scaling (Uniform Pattern)" `
    -Subtitle "Exact heap bytes allocated across N = 10k to 100k (lower is better)" `
    -YLabel "Peak Memory (MB)" `
    -Pattern "uniform" `
    -MetricCol "peak_memory_mb" `
    -FormatStr "0.##" `
    -OutPath (Join-Path $outDir "plot_memory_scaling.svg")

Write-Output "Generated 4 SVG plots in $outDir"
