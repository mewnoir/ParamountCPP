# Build the complete ParamountCPP documentation site.

$ErrorActionPreference = "Stop"

$RepositoryRoot = Split-Path -Parent $PSScriptRoot
$DoxygenOutput = Join-Path $RepositoryRoot "build/doxygen"
$DoxygenHtml = Join-Path $DoxygenOutput "html"
$SiteOutput = Join-Path $RepositoryRoot "build/site"
$ApiOutput = Join-Path $SiteOutput "api"
$Python = Join-Path $RepositoryRoot ".venv-docs/Scripts/python.exe"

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

    & $Python -m mkdocs build --strict --site-dir build/site
    if ($LASTEXITCODE -ne 0) {
        throw "MkDocs build failed with exit code $LASTEXITCODE."
    }

    if (-not (Test-Path $DoxygenHtml)) {
        throw "Doxygen did not generate the expected HTML output at $DoxygenHtml."
    }

    New-Item -ItemType Directory -Force $ApiOutput | Out-Null
    Copy-Item -Path (Join-Path $DoxygenHtml "*") -Destination $ApiOutput -Recurse -Force

    Write-Host "Documentation site generated at $SiteOutput"
    Write-Host "API reference generated at $ApiOutput"
}
finally {
    Pop-Location
}
