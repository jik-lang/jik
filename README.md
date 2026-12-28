# Jik

_A readable, statically typed language that compiles to C and manages memory with regions._

<p align="center">
  <img src="assets/logo/jik-logo.png" alt="Jik logo" width="280" />
</p>

<p align="center">
  <a href="https://github.com/jik-lang/jik/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/jik-lang/jik/actions/workflows/ci.yml/badge.svg?branch=main&event=push"></a>
  <a href="https://jik-lang.org"><img alt="Website" src="https://img.shields.io/badge/website-jik--lang.org-111827"></a>
  <a href="https://discord.gg/cnA8X5yKeA"><img alt="Discord" src="https://img.shields.io/badge/Discord-Join%20chat-5865F2?logo=discord&logoColor=white"></a>
  <a href="docs/development.md#roadmap"><img alt="Status" src="https://img.shields.io/badge/status-beta-b45309"></a>
  <img alt="Backend" src="https://img.shields.io/badge/backend-C-2563eb">
  <img alt="Memory" src="https://img.shields.io/badge/memory-region--based-0f766e">
</p>

## [Try Jik in your browser](https://jik-lang.org/playground.html)

Write and run Jik code in the Playground and see the C it generates.

---

<a id="intro"></a>
## What is Jik?

Jik is a statically typed programming language with a straightforward source-to-C compilation model. It avoids both garbage collection and manual heap allocation.

It provides type inference, optional type annotations, vectors, dictionaries, options, variants, exhaustive enum/variant tables, error handling, a standard library, and a growing package ecosystem. The result is concise source code and predictable generated C.

Jik's defining idea is its memory model: composite values are allocated into regions that determine their lifetime, while compiler checks prevent references across regions with incompatible lifetimes.

## Examples

<a id="hello-regions"></a>
<details open>
<summary><strong>Hello, Regions!</strong></summary>

Functions that return composite values let the caller choose the destination region:

```jik
func default_actions(r: Region) -> Vec[String]:
    return ["Open", "Save", "Quit"][r]
end

func main():
    actions := default_actions(_)
    println("first action: ", actions[0])
end
```

`_` is the current function's local region. For a longer-lived result, pass an explicit `Region` or the region of another composite value.

</details>

<details>
<summary><strong>Parsing a config</strong></summary>

```jik
use "jik/string"

func main():
    text := "host = localhost\nport = 8080\nmode = dev\n"
    settings: Dict[String]

    for line in string::split(text, "\n", _):
        parts := string::split(line, "=", _)
        if len(parts) != 2:
            continue
        end
        key := string::trim(parts[0], _)
        value := string::trim(parts[1], _)
        settings[key] = value
    end

    host := settings["host"]
    port := settings["port"]
    if host is Some and port is Some:
        println("connecting to ", host?, ":", port?)
    end
end
```

</details>

<details>
<summary><strong>Error handling</strong></summary>

```jik
throws func safe_div(x, y):
    if y == 0.0:
        fail("division by zero")
    end
    return x / y
end

func show_div(x, y):
    try value := safe_div(x, y):
        println(x, " / ", y, " = ", value)
    except:
        println("cannot divide ", x, " by ", y, ": ", error_msg())
    end
end

func main():
    show_div(12.0, 3.0)
    show_div(7.0, 0.0)
end
```

</details>

<a id="quick-start"></a>
## Quick start

To install Jik locally:

- [download the latest release](../../releases/latest) for your platform
  - On Windows, choose `*-windows-x64-toolchain.zip` for built-in GCC or the smaller `*-windows-x64.zip` if you already have a compatible C compiler.
- extract the release archive
- add the extracted directory to `PATH`
- from the extracted directory, run `jik help` to confirm the executable works
- run the included hello example: `jik run examples/hello.jik`
- generate C output: `jik tran examples/hello.jik`
- build an executable: `jik build examples/hello.jik`

Jik uses bundled GCC automatically when available. Otherwise, it looks for
`clang`, `gcc`, then `cc` on `PATH`. Use `--cc` or `JIK_CC` to override this choice.
Only `gcc` and `clang` host compilers were tested. MSVC was not tested.

Prefer to skip the installation? [Open Jik in GitHub Codespaces](https://codespaces.new/jik-lang/try-jik?quickstart=1) for a workspace with a terminal, the Jik compiler, and example programs.

## Explore more

See the [examples](examples/) directory for [variants](examples/variants.jik), [tables](examples/tables.jik), more [error handling](examples/error_handling.jik), [word count](examples/word_count.jik), [Dijkstra](examples/dijkstra.jik), [Newton's method](examples/newton.jik), [Game of Life](examples/game_of_life.jik), [Forth](examples/forth.jik), and [C interop](examples/ffi_demo.jik).

## Packages

[Jik packages](https://github.com/jik-lang/jik-packages) provide reusable libraries and C bindings for writing larger programs.

## Showcase

- [Jik compiler](src/jik/) — Jik's self-hosted compiler, written in Jik.
- [Play Missile Defence](https://jik-lang.org/showcase/missile-defence/) — a Jik game built with the [Raylib wrapper](https://github.com/jik-lang/jik-packages/tree/main/packages/raylib).
  - [Source code](https://github.com/jik-lang/jik-packages/tree/main/packages/raylib/examples/missile_defence)
  - Note: the browser demo is a separate WebAssembly build


<a id="build-from-src"></a>
## Building Jik from source

You need Make and Clang or GCC. From the repository root:

```sh
make                       # Build jik
make test                  # Build and run the tests
make help                  # Show build commands
```

Use `make CC=gcc` to build with GCC; Clang is the default. The build uses the
bundled C seed, so you do not need to download a Jik compiler. See the
[development notes](docs/development.md) for bootstrap stages and release builds.

## VS Code support

Download `jik-language-tools-*.vsix` from the [latest release](../../releases/latest). In VS Code, open the Extensions view, select the `...` menu, choose **Install from VSIX...**, and select the downloaded file.

The extension provides syntax highlighting, import-aware standard-library completion, and hover documentation and signatures.

## Further reading

- [Documentation](docs/index.md)
- [Language overview](docs/overview.md)
- [Region-based memory management](docs/overview/08-memory-management.md)
- [CLI reference](docs/cli.md)
- [Standard library documentation](docs/overview/20-standard-library.md)
- [Development notes and roadmap](docs/development.md)
- [Official Jik website](https://jik-lang.org/)
- [Join the Jik Discord community](https://discord.gg/cnA8X5yKeA)
