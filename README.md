# ParamountCPP

A lightweight, typed settings and configuration library for C++ applications.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/CMake-3.22.1%2B-064F8C.svg)](https://cmake.org/)
![Platform](https://img.shields.io/badge/Tested-Windows%20x64-lightgrey.svg)

> **Preview notice (December 7, 2026):** The current 0.1.0 preview is being superseded by a declarative API redesign. Its string-identifier and Registry-centered API is not the intended long-term interface. Do not adopt this preview for new projects. No version tag or GitHub Release is currently published.

ParamountCPP is being redesigned around direct, strongly typed C++ settings members, optional categories, declarative callbacks, and format-independent serialization with extensible type converters.

The core is intended to remain independent of third-party serialization libraries. Optional adapters, such as nlohmann/json, will provide format-specific conversion.

## Current Development

The redesign is taking place on the `redesign/declarative-settings-api` branch. The existing `master` branch is preserved as a reference until the replacement API has been implemented and validated.

The examples and usage instructions below still describe the previous preview API. They are retained temporarily for reference and should not be treated as guidance for new integrations.

## License

ParamountCPP is available under the [MIT License](LICENSE).
