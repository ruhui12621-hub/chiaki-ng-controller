# Run only on a clean hosted Windows runner with no real OBS or PS5 profiles.
$ErrorActionPreference = "Stop"
if ($env:GITHUB_ACTIONS -ne "true" -or $env:RUNNER_ENVIRONMENT -eq "self-hosted") {
    throw "Requires an isolated GitHub-hosted runner"
}
$fake = Join-Path $env:RUNNER_TEMP "obs64.exe"
Copy-Item "$env:SystemRoot\System32\ping.exe" $fake
function Start-TestObs {
    Start-Process -FilePath $fake -ArgumentList "-t", "127.0.0.1" -WindowStyle Hidden -PassThru
}
function Assert-TrayRunning {
    $app.Refresh()
    if ($app.HasExited) { throw "Premature exit $($app.ExitCode)" }
    if ($app.MainWindowHandle -ne 0) { throw "Unexpected visible window" }

}
try {
    $app = Start-Process -FilePath "./chiaki-ng-Win/chiaki.exe" -PassThru
    Start-Sleep -Seconds 5
    Assert-TrayRunning
    $one = Start-TestObs
    Start-Sleep -Seconds 3
    Assert-TrayRunning
    $two = Start-TestObs
    $one.Kill()
    Start-Sleep -Seconds 5
    Assert-TrayRunning
    $two.Kill()
    if (!$app.WaitForExit(12000) -or $app.ExitCode -ne 0) { throw "Failed to exit after OBS" }
    $three = Start-TestObs
    $app = Start-Process -FilePath "./chiaki-ng-Win/chiaki.exe" -PassThru
    Start-Sleep -Seconds 5
    Assert-TrayRunning
    $three.Kill()
    if (!$app.WaitForExit(12000) -or $app.ExitCode -ne 0) { throw "Failed with OBS already running" }
} finally {
    foreach ($proc in @($one, $two, $three, $app)) {
        if ($proc -and !$proc.HasExited) { $proc.Kill() }
    }
}
