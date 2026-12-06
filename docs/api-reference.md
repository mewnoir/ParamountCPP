# C++ API Reference

The API reference is generated from the public headers under `include/Paramount` using Doxygen.

[Open the generated API reference](api/index.html){ .md-button .md-button--primary }

## Build the reference locally

From the repository root, run the documentation build script:

```powershell
.\scripts\build_docs.ps1
```

The script generates the Doxygen HTML reference, stages it temporarily as part of the MkDocs documentation source, and builds the complete site with the API reference under `build/site/api`.

To preview the complete site locally:

```powershell
.\.venv-docs\Scripts\python.exe -m http.server 8000 --directory build/site
```

Open [http://localhost:8000](http://localhost:8000), then use the button above or navigate to [http://localhost:8000/api/index.html](http://localhost:8000/api/index.html).

The reference covers the public Setting, Registry, Registration, snapshot, and adapter declarations. The generated API pages are included in the published documentation site.
