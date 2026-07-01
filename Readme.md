# FrameworkDetect

FrameworkDetect is a lightweight C++ command-line tool that scans a project directory and identifies the frameworks, libraries, build systems, and technologies used by the project.

It works by analyzing configuration files and searching for framework-specific signatures, dependencies, and keywords.

## Features

* Detects popular frontend frameworks
* Detects backend frameworks and runtimes
* Identifies build systems and package managers
* Detects machine learning libraries
* Supports multiple programming ecosystems
* Confidence-based detection scoring
* JSON output support
* Verbose evidence reporting
* Category filtering
* Custom scan depth
* Directory exclusion support
* Colored terminal output
* Fast local scanning with no external dependencies

## Supported Technologies

### JavaScript / TypeScript

* React
* Next.js
* Vue.js
* Nuxt.js
* Angular
* Vite
* SvelteKit
* Express
* NestJS
* Bun
* Jest
* Electron

### Python

* Django
* Flask
* FastAPI
* PyTorch
* TensorFlow
* Streamlit
* pytest

### Go

* Gin
* Echo
* Fiber
* Chi

### Rust

* Actix Web
* Rocket
* Axum
* Bevy
* Tauri

### C++ / Native

* Qt
* Boost
* OpenCV
* Unreal Engine
* CMake

### Java / JVM

* Spring Boot
* Maven
* Gradle

### .NET

* ASP.NET Core
* Blazor

### Other

* Laravel
* Flutter

## Installation

### Build with GCC

```bash
g++ -std=c++17 -O2 -o frameworkdetect frameworkdetect.cpp
```

### Build with Clang

```bash
clang++ -std=c++17 -O2 -o frameworkdetect frameworkdetect.cpp
```

## Usage

Basic scan:

```bash
frameworkdetect .
```

Scan a specific project:

```bash
frameworkdetect ./my-project
```

JSON output:

```bash
frameworkdetect ./my-project --json
```

Save output to a file:

```bash
frameworkdetect ./my-project --json -o report.json
```

Verbose mode:

```bash
frameworkdetect ./my-project -v
```

Filter by category:

```bash
frameworkdetect ./my-project -c Backend
```

Show all matches:

```bash
frameworkdetect ./my-project --all
```

## Example Output

```text
Detected Frameworks

React
Category: Frontend
Confidence: 92%

Next.js
Category: Frontend
Confidence: 88%
```

## Use Cases

* Technology stack discovery
* Security assessments
* Open-source project analysis
* Due diligence and audits
* Development environment reviews
* Build system identification
* Repository reconnaissance

## Requirements

* C++17 compatible compiler
* Windows, Linux, or macOS
* No external runtime dependencies

## License

This project is licensed under the MIT License.
