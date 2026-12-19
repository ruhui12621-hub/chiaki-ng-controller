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
function Start-Linked([int]$owner) {
    Start-Process -FilePath "./chiaki-ng-Win/chiaki.exe" -ArgumentList "--controller-only", "--parent-pid", "$owner" -PassThru
}
try {
    $bad = Start-Linked $PID
    if (!$bad.WaitForExit(10000) -or $bad.ExitCode -eq 0) { throw "Accepted unrelated PID" }
    $directOwner = Start-TestObs
    $direct = Start-Process -FilePath "./chiaki-ng-Win/chiaki.exe" -ArgumentList "--xbox-direct", "--controller-only", "--parent-pid", "$($directOwner.Id)" -PassThru
    $app = $direct
    Start-Sleep -Seconds 4
    Assert-TrayRunning
    $directOwner.Kill()
    if (!$app.WaitForExit(12000) -or $app.ExitCode -ne 0) { throw "Xbox direct owner exit failed" }
    $one = Start-TestObs
    $app = Start-Linked $one.Id
    Start-Sleep -Seconds 4
    Assert-TrayRunning
    $two = Start-TestObs
    $extra = Start-Linked $two.Id
    if (!$extra.WaitForExit(10000) -or $extra.ExitCode -ne 0) { throw "Duplicate controller instance" }
    $one.Kill()
    Start-Sleep -Seconds 5
    Assert-TrayRunning
    $two.Kill()
    if (!$app.WaitForExit(12000) -or $app.ExitCode -ne 0) { throw "Failed to exit after last linked OBS" }

    $app = Start-Process -FilePath "./chiaki-ng-Win/chiaki.exe" -PassThru
    Start-Sleep -Seconds 4
    Assert-TrayRunning
    $three = Start-TestObs
    $extra = Start-Linked $three.Id
    if (!$extra.WaitForExit(10000)) { throw "Duplicate standalone session" }
    $three.Kill()
    Start-Sleep -Seconds 5
    Assert-TrayRunning
} finally {
    foreach ($proc in @($directOwner, $bad, $one, $two, $three, $extra, $app)) {
        if ($proc -and !$proc.HasExited) { $proc.Kill() }
    }
}
