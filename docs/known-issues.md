# Known limitations

Jik is in beta. Bugs and changes are still expected.

## Platforms and tools

- Windows x64 and Linux x64 are the tested release platforms. Use Clang or GCC;
  MSVC is not supported.
- Generated C uses some GCC/Clang extensions, including for `[n of expr]` vector
  initializers. Other C compilers may reject it.
- Generated C can produce compiler warnings.

## Function argument evaluation order

The order in which function arguments are evaluated is currently unspecified
and can differ between C compilers. This matters when an argument changes state
that another argument reads or changes. To require a specific order, evaluate
the arguments in separate statements before calling the function.

```jik
first := values.pop()
second := values.pop()
pair(first, second)
```

## Source builds

The bundled C seed still runs build commands through a shell. Paths containing
special shell characters may cause problems. The primary Jik compiler passes
program arguments directly, without a shell.

## Memory

- Region memory may not meet the alignment needed by some C types.
