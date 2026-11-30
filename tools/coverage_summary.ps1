# Назначение: сводка покрытия по файлам бизнес-логики из отчёта gcov (ИС-02).
$invariant = [System.Globalization.CultureInfo]::InvariantCulture
$targets = @('money', 'dates', 'text', 'security', 'duplicates', 'import_rules', 'import_rules_people', 'import_rules_orders', 'import_rules_device')
$lines = Get-Content -Path 'build\coverage.txt'
$current = ''
$sum = 0.0
$count = 0
foreach ($line in $lines)
{
    if ($line -match "^File '(.*)'$")
    {
        $current = $Matches[1]
        continue
    }
    if ($line -match '^Lines executed:([0-9.]+)% of ([0-9]+)')
    {
        $percent = [double]::Parse($Matches[1], $invariant)
        $total = [int]$Matches[2]
        foreach ($target in $targets)
        {
            if ($current -eq ('src/' + $target + '.cpp'))
            {
                $percentText = $percent.ToString('0.##', $invariant)
                Write-Host ('{0,-24} {1,6}% of {2} lines' -f $target, $percentText, $total)
                $sum += $percent
                $count++
            }
        }
        $current = ''
    }
}
if ($count -gt 0)
{
    $average = $sum / $count
    $averageText = $average.ToString('0.0', $invariant)
    Write-Host ('Average line coverage: {0}%' -f $averageText)
    if ($average -ge 60)
    {
        Write-Host 'Requirement of 60% is met.'
    }
    else
    {
        Write-Host 'Requirement of 60% is NOT met.'
    }
}
else
{
    Write-Host 'Coverage percentages not found.'
}
