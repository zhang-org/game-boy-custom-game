# Windows version of test.sh: tests the room code service (node) and the real Linux server in Docker, on this computer.
# Nothing online, never the real keys. Needs Docker Desktop, node and python. From this folder: .\test.ps1
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$key = "test-family-key-0123456789" # only for tests
$port = 55992
Write-Host "== the room code service (..\relay\test.mjs)"
node ..\relay\test.mjs; if ($LASTEXITCODE) { throw "the service" }
Write-Host "== the real Linux server, in Docker"
Push-Location ..\..
docker build -q -f multiplayer/server/Dockerfile -t park-server-test . | Out-Null
$built = $LASTEXITCODE
Pop-Location
if ($built) { throw "docker build" }
docker run -d --rm --name park-server-test -p "${port}:55446/udp" -e "FAMILY_KEY=$key" park-server-test | Out-Null
if ($LASTEXITCODE) { throw "docker run" }
Start-Sleep 2
$ticket = node ..\relay\test.mjs --print-ticket $key
python test_client.py 127.0.0.1 $port $key $ticket
$r = $LASTEXITCODE
docker logs park-server-test 2>&1 | Select-Object -Last 5
docker stop -t 5 park-server-test | Out-Null
if ($r) { throw "the server in Docker" }
Write-Host "== all good"
