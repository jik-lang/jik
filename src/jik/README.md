# Jik compiler

Jik's compiler is written in Jik. It parses each module into an abstract syntax
tree (AST), records what it learns about names, types, and regions on that tree,
and generates C directly from it.

Start with `analyze` in [compiler.jik](compiler.jik). It loads the program and
calls [semantic::analyze_program](semantic/semantic.jik), where you can see the
checks in the order they run. This is where `jik check` stops. `jik tran` goes
on to generate C. For `jik build` and `jik run`, the [CLI](cli/native_build.jik)
also invokes the host C compiler.

## Following a call through the compiler

In [regions_basic.jik](../../examples/regions_basic.jik), the function
`add_notes` takes a `Notebook` and appends a string to its list of notes.

```jik
push(book.notes, "automatic note")
```

The notebook belongs to the caller. How does the compiler make sure the string
will still be there after `add_notes` returns?

### Loading and parsing

The [module loader](modules/module_loader.jik) starts with the entry file and
follows its imports. For each file, the [lexer](lexer/lexer.jik) produces tokens
and the [parser](parser/parser.jik) builds the module's [AST](parser/ast.jik).
At this point the tree describes a call with two arguments, a field access
and a string literal.

[Program](program.jik) holds all the modules for one compilation. Each module
keeps its original ID. The [module graph](modules/module_graph.jik) checks for
import cycles and computes two orders for visiting those IDs. Analysis visits
dependencies before their importers. Global initialization also puts imports
first, but sibling modules can run in a different order. That distinction
matters when initializers have side effects.

### Names and types

[Resolution](semantic/resolution/resolve.jik) connects names to declarations.
In our example, `book` refers to the parameter of `add_notes` and `push` is a
builtin.

[Type inference](semantic/typing/inference.jik) collects constraints from
declarations and expressions, then solves them until no types change. Knowing
that `book` is a `Notebook` lets it look up the field `notes` and determine
that its type is `Vec[String]`.

The [type checker](semantic/typing/typecheck.jik) checks that the arguments
satisfy the rules for `push`. The vector holds strings and the second argument
is a string, so the types agree.

### Regions

The vector stores a reference to the string. If the function allocated the
string in its local region, the notebook would hold a dangling reference as
soon as the function returned.

[Region analysis](semantic/regions/regions.jik) can choose where to allocate
a fresh literal. Here it records the vector's region as the destination for
`"automatic note"`.

Now consider the alternative shown in the same example.

```jik
scratch := ["temporary"]
push(book.notes, scratch[0])
```

The types still agree, but `scratch[0]` refers to a string already allocated
in the function's local region. The compiler rejects the call because the
notebook can outlive that string.

### C generation

Once all modules pass analysis, [codegen.jik](codegen/codegen.jik) emits a
single C translation unit. [type_support.jik](codegen/type_support.jik) emits
the data layouts and helpers for types such as `Vec[String]`.
[operations.jik](codegen/operations.jik) translates function bodies. For the
original call, it uses the destination recorded on the literal to allocate
the string in the notebook's region before appending it.

## Building and testing

From the repository root, run `make` to build the compiler with the bundled
[C seed](../seed/) or `make test` to build it and run the [tests](../../test/jik/).
See the [development notes](../../docs/development.md#building-and-testing)
for prerequisites and bootstrap tests.
