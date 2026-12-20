# T# v3.1.0

The T# Programming Language — written by Dylan Armstrong, 2026, in C++ with ANTLR.

T# is a statically typed, C#/Java-inspired programming language with classes, interfaces, enums, generics, imports, a growing standard library, and a native interpreter runtime.

## Highlights

- C#/Java-style syntax
- Static type declarations
- Classes, inheritance, interfaces and enums
- Generic classes such as `Dictionary<K,V>`, `Vector2<T>`, `Vector3<T>`, `Matrix2<T>` and `Matrix3<T>`
- Multi-file programs with `import`
- Standard library modules
- Built-in math, file, array, type and system functions
- Runtime memory address inspection through `address(value)`
- ANTLR-based parser
- C++20 interpreter runtime

## Changelog

### v3.1.0

Added a **Mark and Sweep garbage collector into the language**, this helps free objects on the heap after being allocated and also helps with some bugs noticed with circular data structures. Basically, `std::shared_ptr` or smart pointers in general in C++ can't handle circular data structures. So, I have introduced a mark and sweep garbage collector into T# that helps to solve this problem.

---
**How does Mark and Sweep work?**

Mark and Sweep is a garbage collection algortihm that can be useful for the implementation of garbage collectors in programming languages. It works in two specific phases: the **mark** phase and the **sweep** phase.

---

**Mark Phase**

Marks objects "alive" by traversing through all object references. 

---

**Sweep Phase**

Scans entire heap from start to finish and if any object is found without an "alive" mark, the memory is reclaimed for another object to use.

---

**ManagedHeap**

The ManagedHealth is a new internal T# data type that is responsible for tracking and managing heap-allocated objects. This includes instantiated objects, arrays, dictionarys, etc.

T# uses a reference-count assisted, non-moving Mark and Sweep garbage collector. This means that while reference counting is still being utilised, the garbage collector can also identify and reclaim unreachable objects that form circular references.

---

Also, you can run `--gc-stats` when running a T# program to see the garbage collection stats.

### v3.0.2

- Added native extension support (mainly for Rise to work with plotting windows graphically).

### v3.0.1

- Minor updates to version string (include website link).
- Removed bloat/unncessary information from the README.

### v3.0.0

#### New Features and Fixes:
---
**Static Typing/Type Safety (MASSIVE enhancements)**: A much better static type system is now in the language. 

#### How does it work? 
T# now has a **compile-time static-type checking system**. The compiler (or really interpreter in this case), infers the expression types, resolves symbols, checks assignments and method calls for their types. Then, ONLY if there are no errors (including type errors) is the T# bytecode generated.

#### What about generic types?
When a method call of a generic class's method is called it constructs a substituion map e.g.
```
K -> string
V -> int
```
It then susbtitutes the generic parameter types in the method signature before checking the supplied arguments.

#### With spawn/await concurrency?
T# (see the next part below on concurrency/multithreading), now has `spawn` and `await` for concurrency (similiar in a way to Go's goroutines). The way this works with static typing is similiar but the type checker treats `spawn` as producing a task and `await` as extracting the return type of that task.

So:
`await task<long>` actually produces a value of type `long`.

#### Is it type safe?
Short answer: No. It definetly has a sound type system now (which is LOTS better than the old system), but I still wouldn't call it type safe. Why? Certain expressions could be out there that can produce an empty type. Type systems are one of the hardest parts of any language. Further testing is required.

---

**Concurrency and multithreading in T#**: As mentioned in the type system part of this version changelog, added `spawn` to spawn tasks on different threads in T# and `await` to call those tasks spawned using `spawn`. This means multiple tasks can be ran on different threads allowing for T# concurrency and multithreading - giving great performance benefits.

---

**Nullable/optional types**: nullable/optional support in T#. If you use a `?` after the type name - you can make the variable a nullable meaning it can have a value of the given type OR be marked `null`. This supports null safety.

---

**readln**: The `readln` function in T# - allows for a developer to take user's input in T#.

---

**datetime**: `datetime_now()` allows for the current date and time to be stored in a value of type `long`, whilst you can format it also using `datetime_format()` and add days to the datetime using `datetime_add_days(datetime: long, days: int)`. For an example, see: `examples/datetime.tsharp`.

---

#### New Standard Library Data Types
**std.math.Calculus**: A data type that adds support for calculus operations (such as differentiation, integration, etc. in T#)

**std.math.Optimization** A data type that adds support for optimization and gradient descent in T#.

**std.math.Statistics** A data type that adds support for operations such as mean, standard deviation, etc in T#.

---

### v2.0.0

Full Bytecode system, ready for production usage.

### v2.0.0-beta1

Bytecode update. The whole language now runs on a VM/bytecode system instead of the old tree walking interpreter, giving HUGE performance benefits.

### v1.0.0

Final bug fixes primarily in the ANTLR graz1mmar specification.

### v1.0.0-betarc

This will be the final beta before a full release of the language.

**Fixes**:

- Fixed bugs with arrays. This includes bugs with array types and array intitialisation within the interpreter. Arrays should now behave much better than what they did before.

**General Code Patching**:

- Commented out the T# codebase a lot more.
- Added formatting properly via `clang-format`.

### v1.0.0-beta5

Added a larger standard library and developer tooling scaffolding.

**New Standard Library Math Types**

- `std.math.Vector2`
- `std.math.Vector3`
- `std.math.Matrix2`
- `std.math.Matrix3`

**New Standard Library Areas**

- `std.collections.Dictionary`
- `std.io.File`
- `std.math`

**Developer Tooling**

- Added a VS Code extension scaffold.
- Added TextMate grammar highlighting for `.tsharp`.
- Added snippets for common T# declarations.
- Added an LSP server scaffold for diagnostics, completions, hover and document symbols.

**Type System Progress**

- Added stricter runtime-backed type validation for variables, fields, arguments and return values.
- Added initial support for generic placeholder types such as `T`, `K` and `V`.
- Added support for constructor calls inside expressions, e.g. `return Vector2<T>(x, y)`.

### v1.0.0-beta4

- Multi-file program support.
- New `address(value)` built-in function.
- Fixed instance method calls such as `obj.Serialize()`.
- Fixed parser/tree lifetime issues affecting multi-file execution.
- Fixed inherited field initialisation for derived classes.
- Improved object member access and assignment.
- Added function argument count validation.
- Added constructor arity validation.
- Corrected block control flow for `return`, `break` and `continue`.
- Fixed numeric `+=`, `-=` and floating-point subtraction behaviour.
- Fixed `print()` and `println()` to correctly print all supplied arguments.

### v1.0.0-beta3

- Improved object/member calls.
- Added multi-file loading foundations.
- Added runtime safety improvements.

### v1.0.0-beta2

- Added type casting methods.
- Added `size()`, `sort()`, `push()`, `pop()` and `typeof()`.

## Building

T# requires ANTLR and C++20.

### Windows

```powershell
.\build.ps1
```

### macOS / Linux

```bash
./build.sh
```

## Running Programs

Run a single file:

```powershell
.\build\Release\tsharp.exe .\examples\demo.tsharp
```

```bash
./build/tsharp ./examples/demo.tsharp
```

## Open Source and Free

T# is open source and free to use, run and contribute to.

Pull requests are welcome.

## Credits

Written and founded by Dylan Armstrong in 2026.

Have fun.
