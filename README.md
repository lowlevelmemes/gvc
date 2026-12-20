# gvc

gvc is a GCC front end for the [V programming language](https://vlang.io).
It compiles V to object code with GCC's optimisers and code generators,
without going through C, and is driven like `gcc`:

    gvc -c -O2 helper/*.v -o helper.o
    gvc -O2 main.v helper.o -o program

It follows [V's documentation](https://docs.vlang.io/), and where that is
silent, the official V compiler. Its manual is `gcc/v/gvc.texi`
(`info gvc`). The rest of this tree is GCC 16: see <https://gcc.gnu.org/>,
and the `COPYING*` files for its licences.

## Building

    ../gvc/configure --enable-languages=c,v --disable-multilib
    make && make install

## Differences from the official V compiler

By default, gvc takes the programs that the official compiler takes, and
does what it does, but where that is unsafe, unsound, inconsistent or
against V's documentation. `-fv-issue-compatible` follows the official
compiler there too.

### Because it is a GCC front end

- It is a compiler, not a build tool: it compiles one module per command
  line into an object file, linked like C's. GCC's options replace V's:
  `-D` for `-d`, and `-O2 -flto`, `-Werror` and `-fno-assert` for `-prod`.
  `v fmt`, `v install`, `v test` and the other commands of the `v` tool
  have no counterpart.
- There is no C compiler behind it: `#include`, `#flag`, `#pkgconfig` and
  the other `#` directives are errors. C functions, types and globals are
  declared in V, and their libraries are linked as usual.
- `libv` provides `builtin`, `math`, `strings`, `strconv`, `time`, `sync`,
  `rand` and `os`. Modules that need a C compiler (`json2`, `net.http`,
  `db.*`), the ORM's `sql` blocks, `$html` and `$veb.html`, whose
  modules libv lacks, `@[live]` and `$dbg` are not supported.
- The Boehm collector manages memory, or nothing does with `-fv-gc=none`.
  Panics unwind the stack with GCC's exception handling.
- `$comptime` compiles and runs a native helper program, which is limited
  in CPU time (`-fv-ctfe-time-limit`) and memory rather than in steps,
  and cannot run under a cross compiler.
- Symbols are named as the official compiler names them, so that C and
  assembly refer to them alike, but those of the module `main` keep their
  `main__` prefix, as other modules keep theirs, and those of a module
  `a.b` start with `a__b__`, which the official compiler shortens to
  `b__` unless another module is named `b` too.
- `__global` needs no `-enable-globals`. Constants and globals with
  constant initialisers are static data, which code that runs before the
  modules are initialised can use.

### Additions, for low-level programs

- `-ffreestanding` compiles V without an operating system, for kernels
  and firmware: the run time reaches the environment through glue
  functions that the program provides.
- `@[before_vinit]` marks code that runs before the V run time is
  initialised, and gvc checks that it does not rely on it.
- `-fv-import-cycles` lets modules import each other.

### Stricter rules, for memory safety

The official compiler lets safe code break memory safety in ways that V's
documentation leaves room to refuse, and gvc refuses them where it does.
The official compiler accepts all of these, or only warns or notes about
them:

- conversions to pointers from incompatible types (a `voidptr`, another
  reference, an array, a function, a computed address of a struct, an
  interface value, the elements of an array cast to an array of
  references),
  implicit ones included, outside `unsafe`, functions that take a
  reference used where they would be given a `voidptr` (or a reference
  to a reference or a function where they would be given a reference to
  a `voidptr`), and functions comparing references to another type than
  the elements given to `sort_with_compare`;
- arrays whose elements would be null references, functions or
  interfaces, function and interface fields left out of struct literals,
  map values of references or interfaces read without `or {}`, and
  globals that would start out null;
- `asm` blocks, union reads, calls of `@[unsafe]` functions, arrays made
  of their fields, `array{data: p, len: n}`, and `++` and `--` of pointers
  outside `unsafe`;
- the methods with a reference receiver of instances of generic structs
  that can change, taken as values outside `unsafe`, which the official
  compiler refuses for other structs;
- the addresses of the payloads of mutable sum types and of the fields of
  the elements of mutable arrays, which move;
- writes to the fields of arrays, increments and in-place changes through
  variables that share the arrays or maps of an immutable value, and
  `mut` methods on immutable fields;
- shared values used outside `lock` and `rlock` blocks, but for the
  single operations on a shared map or array, which lock it by
  themselves, and for what `unsafe` code reads;
- smart casts read after the value may have been replaced: they end where
  the compiler sees it, and are checked at run time elsewhere;
- `atomic` values of what cannot be atomic, and shared variables captured
  in closures without `shared`, which the closure then reads and writes
  without locking them.

The stores, increments and compound assignments of `atomic` variables,
fields and globals are atomic operations, where the official compiler
makes only the increments and decrements of fields atomic.

Locals that a callee may keep a reference to live on the heap, where the
official compiler leaves some of those references dangling.

### Other deliberate differences

- A global is scoped to its module, like any other symbol, and named
  `mod.name` elsewhere, rather than visible by its bare name in every
  module, where it silently takes over locals of the same name.
- With `-fv-gc=none`, a growing array leaves its old storage, rather than
  freeing what copies of the array still use.
- A global that `@[_linker_section]` places needs a constant initialiser,
  as the program's loader reads it before the program runs.
- A method bound to an element of an array or a value of a map,
  `a[i].method`, which may move, has its own copy of a value receiver,
  which a `mut` method changes, where the official compiler refers to
  the element.
- An anonymous function may not redeclare what it captures, nor `select`
  receive into a new variable of the name of one around it, as V's
  documentation has no exception to its ban on shadowing for them.
- A reference is no condition, also of a C `for` loop, as V's
  documentation has it outside translated files, where the official
  compiler takes it for whether it is not null.
- A method of the `mut:` section of an interface needs a `mut` or
  reference receiver in the types that implement it, as V's
  documentation has it, where the official compiler takes any receiver.
- The shadowings that the official compiler warns or notes about, of a
  constant or a function by a variable of `:=`, are `-Wshadow` warnings,
  on by default; `-Wshadow` also reports those that it accepts, as in C.
- `strings.Builder.indent` keeps the bytes of UTF-8 sequences as they
  are, where the official one writes each byte as a rune of its own, and
  `Builder.grow_len` fills what it adds with zeros, so needs no `unsafe`.
- An `os.File` reads and writes its file descriptor, without the C
  library's buffering, so `setvbuf`, `set_buffer` and the like change
  nothing; `os.vfopen` gives a C `FILE` for C functions that want one.
- `time.load_location` reads the time zones of `ZONEINFO`, of the
  system's database and of the registered loaders, but has no
  `zoneinfo.zip` of a V installation to fall back on.
- Arithmetic promotes an integer only to a type that holds all its
  values, as V's documentation has it, so `u64 * i64` needs a cast, where
  the official compiler takes the type of the wider or the left operand.
- A global that is an array of structs starts out with the defaults of
  their fields, as other arrays do, where the official compiler leaves the
  elements zero, without locks for their shared fields.
- Arithmetic on two values of an alias gives the alias, and that of one
  with other numbers the type that it names, wherever the result goes; the
  official compiler has it so for variables, but prints `a * 2` as the
  alias and takes `a + b` for the other type in `typeof` and as a type
  argument.
- A union prints without its members, which the official compiler reads
  all of, whichever holds the value.
- A `?&T` that is `none` prints as `&Option(none)`, as it does in a
  struct field, where the official compiler shows `&Option(&nil)` for a
  variable.
- `T{}` of a generic `T` that is a reference to a number or a string
  refers to a zero value, rather than being the null reference of the
  official compiler, as safe code has no null references.
- `strconv.atof_quick` takes the exponents that are out of its tables of
  powers of ten for infinities or zeros, where the official one reads past
  the tables.
- An if guard on `a#[i]` counts a negative index from the end, as the
  index does elsewhere, where the official compiler's guard fails.
- Two methods of a name for the same receiver pattern of a generic type,
  `Expect[[]T]` and `Expect[[]U]`, are duplicates, where the official
  compiler takes the first.
- A closure that captures a fixed array with `mut` changes its own copy,
  as V's documentation has it, where the official compiler shares the
  array.
- An element of `...args` that does not fit the parameter that it is
  given to panics, where the official compiler passes a zero value.
- What a condition or a cast takes out of an interface prints alike
  however the interface was made, where the official compiler puts an
  `&` in front of what was given as a reference, and an automatic `str()`
  that an interface calls gives what printing does, where the official
  compiler leaves out the names of aliases and interfaces.
- An alias declares the type parameters that it uses, where the official
  compiler takes the others for `int`.
- What the official compiler loses in some places works: the base and the
  width of `${x:+08x}`, the elements of `T{a, b}` for an array type `T`,
  the modules in the names that `type_name()` gives, the members that a
  union literal gives, over which it writes the default values of the
  others, and the `sizeof` of parameters that are `mut`, sums or fixed
  arrays, for which it gives that of a pointer. `Enum.from` takes the
  names that `str()` gives, also of values declared as `@type`, and a
  constant that a function literal of a function called by an initialiser
  reads is initialised before it. `$if T !is &V` is the opposite of `$if T
  is &V`, a quotient of a signed and an unsigned integer is that of their
  values, and a branch of an `if` that gives a float is not cut to the
  integer of another.
- What V's documentation forbids is refused also where the official
  compiler misses it: changes to immutable values through reflection,
  `for mut`, embedded structs and generic functions, fixed arrays taken
  for pointers, integers assigned to enums through reflection, and
  variables of nested `unsafe` blocks that shadow others.

## Issue-compatible mode

`-fv-issue-compatible`, off by default, makes gvc behave as the
official compiler does, its bugs and inconsistencies included, as closely
as a GCC front end can. Programs are as safe as with the official compiler,
and no safer: the stricter rules give its warning or note, if any, instead
of an error, and smart casts are not checked at run time. The other
deliberate differences take its behaviour, `-fv-unscoped-globals`
included, and `@[before_vinit]` is an unknown attribute. Locals that the
official compiler leaves references to dangling still live on the heap, as
what such programs do is undefined.
