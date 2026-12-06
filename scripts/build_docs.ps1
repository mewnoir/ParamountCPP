# Build the complete ParamountCPP documentation site.

$ErrorActionPreference = "Stop"

$RepositoryRoot = Split-Path -Parent $PSScriptRoot
$DoxygenOutput = Join-Path $RepositoryRoot "build/doxygen"
$DoxygenHtml = Join-Path $DoxygenOutput "html"
$ApiSource = Join-Path $RepositoryRoot "docs/api"
$SiteOutput = Join-Path $RepositoryRoot "build/site"
$Python = Join-Path $RepositoryRoot ".venv-docs/Scripts/python.exe"
$ApiSourceCreated = $false

if (-not (Test-Path $Python)) {
    throw "Documentation environment not found. Create .venv-docs and install requirements-docs.txt first."
}

Push-Location $RepositoryRoot

try {
    New-Item -ItemType Directory -Force $DoxygenOutput | Out-Null

    & doxygen Doxyfile
    if ($LASTEXITCODE -ne 0) {
        throw "Doxygen generation failed with exit code $LASTEXITCODE."
    }

    if (-not (Test-Path (Join-Path $DoxygenHtml "index.html"))) {
        throw "Doxygen did not generate the expected HTML index at $DoxygenHtml."
    }

    if (Test-Path $ApiSource) {
        Remove-Item -Path $ApiSource -Recurse -Force
    }

    New-Item -ItemType Directory -Force $ApiSource | Out-Null
    $ApiSourceCreated = $true

    Copy-Item -Path (Join-Path $DoxygenHtml "*") -Destination $ApiSource -Recurse -Force

    & $Python -m mkdocs build --strict --site-dir build/site
    if ($LASTEXITCODE -ne 0) {
        throw "MkDocs build failed with exit code $LASTEXITCODE."
    }

    Write-Host "Documentation site generated at $SiteOutput"
    Write-Host "API reference generated at $(Join-Path $SiteOutput 'api')"
}
finally {
    if ($ApiSourceCreated -and (Test-Path $ApiSource)) {
        Remove-Item -Path $ApiSource -Recurse -Force
    }

    Pop-Location
}
