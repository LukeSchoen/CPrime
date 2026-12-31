# cprime architecture

A C++ compiler is both small and fast when the front end is wired straight to
the back end and complexity is expressed as case tables.

The implementation is ISO C99 and builds as one translation unit. The Windows
build uses the Win32 host API; `CPRIME_LINUX_HOST` selects a POSIX host adapter
for native Linux development. The target language remains C++17; host C99 and
target C++17 are separate contracts, so the implementation language never
narrows the programs cprime accepts.

The experimental `-target linux` path writes static x86-64 ELF executables and
supports multiple source files with statically defined symbols. Generated code
still uses CPrime's Windows x64 calling convention, not Linux SysV; ELF objects,
system-library linking, and exception handling are not implemented.

## 1. The one very fast function

The required model is one declaration/statement loop named `cprime_stmt()`. It
pulls the next token, decides what it is, parses or emits, and uses the same
loop for expressions and statement bodies.

The current compile path is not yet unified with that model. Compilation enters
`cprime_parse_unit()` and `cprime_global_declaration()`; `cprime_stmt()` currently drives
the phase-0 token walk used by token and statistics commands. The profile gate
therefore fails G7.1 rather than treating the split path as complete.

The target hot path is the statement loop fused with lexing and emission.
`cprime_lex()` turns bytes into tokens and `cprime_emit()` appends machine code and
relocations.

M1 **The target hot path is `cprime_stmt -> expression parsing -> emission`,
fused.** There is no AST. What the parser sees once is emitted once. A construct
that cannot be emitted on the spot is captured as tokens and replayed (mechanism
M3). Unifying the current phase-0 walker and compile parser is the G7.1 blocker.

The design constraints that fall out of this:

- The loop is the profile. `gates.md` G7.1 requires that `cprime_stmt` holds more
  than half of leaf time and no other single function holds more than one tenth.
- Nothing on the hot path allocates. Tokens, types and symbols come from a bump
  arena (M4); the loop never calls the operating system, never grows a container,
  and never takes a lock.
- Every dispatched decision is one `switch` on a token kind, not a chain of
  probes. Adding a keyword is one `case`.

## 2. No IR

There is no intermediate representation, and there is no pass list. The pieces
an IR usually carries are carried directly:

| an IR would hold | cprime holds instead |
|---|---|
| instructions to be selected | bytes, selected as they are parsed |
| a symbol table for codegen | the same symbol table the parser uses |
| a type graph for a lowering pass | one `CprimeType` value, built once |
| a template instantiation list | a token string plus a replay cursor (M3) |
| a constant-expression tree | an evaluator over tokens (M5) |

When a feature seems to need a pass, the answer is a case table entry, not a
pass. The only post-hoc work in the compiler is a single forward peephole over
the bytes just emitted (`cprime_finish_body()`, below), because the emitter is
allowed to be naive and clean up its own tail.

## 3. Token replay

M3 **Token replay** is how every construct that is needed more than once, or
later than it is seen, is compiled. A token string (a contiguous slice of an
arena the tokenizer owns) can be:

- captured while parsing (a template body, a default argument, a lambda body, an
  inline function, a `decltype` operand, a default member initializer);
- substituted (template argument substitution, macro expansion, `if constexpr`
  pruning);
- replayed (instantiation, lambda lowering, inline emission at each call site).

Replay runs the same declaration and grammar machinery over the captured tokens
with a substituted scope. There is no separate instantiation grammar or
lowering pass: an instantiation is a replay that emits in place. Unifying that
machinery under the required `cprime_stmt()` entry point is the G7.1 refactor.

Three rules keep replay from becoming a second compiler:

- A replay carries an explicit, bounded work item (the tokens, the substitution
  environment, the target scope, and a step budget). It is a value, not a stack
  frame hidden behind `setjmp`.
- Replay never restarts the translation unit and never re-enters a construct
  that already finished; the only re-entry is a queued instantiation, which the
  loop drains when it is idle.
- Every replay is bounded by the step budget in M5, so runaway instantiation is
  a diagnostic, never a hang.

## 4. Case tables

M4 **Case tables** are how the compiler models the decisions that carry the real
complexity of C++: overload resolution, template argument deduction, implicit
conversion ranking, class-layout questions, and braced-initialization. Each is
an ordered list of cases, each case a small predicate over operand shapes plus
the action it implies. Adding a rule to the standard is adding a row, not
threading a new branch through three passes.

The tables and their homes:

- **Deduction** (`cprime_deduce.case`): matches a parameter pattern against an
  argument shape and produces bindings; the argument-deduction, class-template
  and `auto` cases are the same table with different start shapes.
- **Overload resolution** (`cprime_overload.case`): the standard's ranking as an
  ordered table - exact match, promotion, conversion, user conversion, ellipsis -
  with the tie-breakers (template vs non-template, more specialized, better
  conversion sequence) as explicit rows.
- **Conversion ranking** (`cprime_convert.case`): the conversion-sequence table,
  including references, qualification, and list-initialization narrowing.
- **Class layout** (`cprime_layout.case`): the member, base and vtable layout rules
  for the host ABI, expressed as cases over member kinds and bases.

The invariant: a decision is made by walking a table and returning the first
match, and the chosen row is available as evidence. The `-why` diagnostic prints
which row fired for a given expression, which is what makes overload and
deduction behavior testable rather than merely observed.

M2 **Failure is a value.** A case that fails returns a failure with a reason and
a location. Substitution failure in the immediate context (SFINAE) is exactly
this value traveling up the deduction table. There is no `longjmp` into a
half-built state on this path; every failure returns to a defined point with the
compiler's state intact.

## 5. The data model

Everything is an index into a flat, arena-backed array, because indices survive
arena growth and are cheap to copy into the case tables.

- **Arena.** One bump allocator for the whole run. It never frees. Sizing is
  from the input (bytes in, tokens out), not from a fixed maximum.
- **Tokens.** A `CprimeTok` is a small tagged value: kind, and for identifiers and
  literals a slice into the source or the macro buffer. Token strings are
  contiguous slices, so replay is a pointer and a length.
- **Types.** A `CprimeType` is a small value: kind, size, alignment, flags, and an
  index to a `ref` for the compound parts (pointee, member list, parameter list,
  template argument list). Types are interned so identity is index equality.
- **Symbols and scopes.** A `CprimeSym` is a name, a type, a storage class, a
  location, and the emission state. Scopes are a parent index plus a hash of
  names to symbol indices. Lookup is a walk up the parent chain, and the walk is
  the one place the C++ lookup rules live.

The single rule: **one derivation per use.** If two mechanisms both need a
value, it is computed once and stored on the token, type or symbol that owns it.
This mirrors the standing CPrime bar and is the main source of both size and
speed.

## 6. The emit hook

The backend is one function surface, `cprime_emit()`, with a byte-level form and a
few operand convenience wrappers. The code generator decides *what* to emit at
the point of parse; the hook decides only *how* to lay bytes down and record a
relocation. Keeping the hook tiny is what keeps the backend from becoming a
second language.

The x86-64 encoder, the relocation list, and the object writer (PE/COFF first,
ELF second) sit behind the hook. The object writer is a byte builder and a
relocation table; it has no opinions about the language.

`cprime_finish_body()` is the one exception to "no post-hoc work": a single forward
pass over a function's bytes that removes the emitter's own obvious waste -
redundant `mov reg,reg`, a store immediately reloaded, a jump to the next
instruction - and fixes up its own branch displacements. It is the only pass,
and it is bounded and data-gated so it costs less than it saves or it does not
land.

## 7. Graceful degradation

Every input ends in exactly one of three states, and the compiler chooses the
state explicitly:

| state | meaning | required behavior |
|---|---|---|
| **accepted** | implemented and correct | code is emitted; the corpus verifies behavior |
| **rejected** | not built yet, or C++20 and later | a diagnostic with a stable code and a source location, naming the construct |
| **internal** | an invariant was broken | a diagnostic with a code, a location, and the last construct; never a crash |

The law between these states is absolute: **a construct is either accepted or
rejected; it is never accepted and then wrong.** Silent miscompilation is the
only unrecoverable failure, so the corpus is built to catch it differentially
and the fuzz corpus is built to catch crashes and hangs.

There is no `approximated` state.  A construct that cannot be done right yet is
rejected, with a diagnostic that names it, and the rejection goes on the work
list in `compatibility.md` - it is never quietly compiled to something close
enough.  The gate `G6.3` is what keeps that honest, and the destination is that
the rejected set is empty of C++17.

## 8. What this design buys, and what it costs

Buys:

- No IR parse, no IR build, no IR walk, no instruction selection: the fastest
  possible path from token to bytes, and the smallest possible code.
- One place per concern: one lexer, one loop, one emitter, one lookup, four case
  tables. The compiler is small because it is not doing each job twice.
- The hot loop is small enough to be understood and tuned as a single body.

Costs, which the plan pays for explicitly:

- Template and overload support live in case tables and replay, which are harder
  to write than an IR lowering but cheaper to run and far smaller.
- A plain code generator, deliberately, as a starting point and not as a rule.
  Output starts out less optimised than a full compiler's, and the guidance in
  `readme.md` is that an obvious waste in the output is worth removing whenever
  removing it does not cost compile time - a register held for the few
  instructions that use it, a constant folded into the operation that consumes
  it.  A change that does cost compile time is a trade to be measured and named.
  `cprime_finish_body()` above is the post-hoc half; there is no pass list.
- Single-pass means some constructs must be captured and replayed rather than
  reread, so the token buffer must stay live for the whole unit. That is a
  memory cost, bounded by the input and named in the memory gate.
