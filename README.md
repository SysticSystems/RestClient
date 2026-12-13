# Systic.Net.RestClient

A C++23 module library wrapping `libcurl` for HTTP/REST communication and chunked payload streaming.

## Overview

`Systic.Net.RestClient` isolates third-party C headers inside a private translation unit while exposing a clean C++23 module interface (`.ixx`). This prevents header pollution, macro leakage, and `clang-scan-deps` friction in downstream projects.

### Features

- **Pure C++23 Module Interface:** Exports `HeadersBag`, `Response`, `HttpError`, and `RestClient` without leaking `curl.h`.
- **Standard REST Verbs:** Supports `GET`, `POST`, `PUT`, `PATCH`, and `DELETE` (`remove`).
- **Exception-Free Error Handling:** Uses `std::expected<Response, HttpError>` for explicit error propagation.
- **Chunked Streaming:** Provides `download_stream` with a `std::span<const char>` callback to process large payloads (such as OCI container layers) without buffering the entire body in memory.
- **Progress Telemetry:** Optional `ProgressCallback` reporting transferred and total byte counts for progress tracking and transfer cancellation.

---

## Repository Structure

```text
├── src/
│   ├── RestClient.ixx        # Public C++23 module interface
│   └── RestClient.cpp        # Private libcurl implementation
├── tests/
│   └── ...                   # GTest unit test suite
├── bench/
│   └── ...                   # Google Benchmark suite
├── CMakeLists.txt            # Build specification (CMake 3.28+ / Ninja)
├── conanfile.py              # Conan dependencies (libcurl, GTest, Benchmark)
├── VERSION                   # Semantic release version
└── synapse.sh                # Containerized workflow launcher
```

---

## Usage Example

```cpp
import std;
import Systic.Net.RestClient;

using namespace Systic::Net;

int main() {
    RestClient client;
    HeadersBag headers;
    headers.set("Accept", "application/json");

    auto res = client.get("https://api.example.com/status", headers);
    if (!res) {
        std::println(stderr, "Request failed");
        return 1;
    }

    if (res->is_success()) {
        std::println("Status: {}, Body: {}", res->status_code, res->body);
    }

    return 0;
}
```

---

## Build & Development (Systic Synapse)

This project uses **Clang**, **CMake (3.28+)**, **Ninja**, and **Conan 2.0**. All builds and tests execute inside an isolated OCI container via Systic Synapse. Ensure Podman or Docker is available on your host.

### 1. Environment Setup

Copy the example environment configuration if needed:

```bash
cp .example.env .env
```

### 2. Containerized Build Commands

Create the OCI development environment:

```bash
./synapse.sh create
```

Build and run tests inside the container (supports `relwithdebinfo`, `release`, or `debug`):

```bash
./synapse.sh run --type=relwithdebinfo
```

---

## Coding Style & Static Analysis

- **Formatting:** Uses the repository's `.clang-format` rules (4-space indentation, same-line opening braces, 100-character line limit, sorted includes).
- **Static Analysis:** Enforced via `.clang-tidy` (bug-prone, correctness, performance, readability, and naming conventions treated as errors).