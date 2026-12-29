# the `-why-expr` corpus

Each file here is compiled with `cprime -why-expr`, which prints one decision row
for every call it resolves - the chosen function and the rank of each argument.
`tools/run.exe -Gate why` diffs that output byte for byte against
`tests/golden/why/`.  This is the evidence `G3.2` asks for: an overload decision
is a row you can read, not a behaviour you infer.

The row names are the ladder in `architecture.md`: `exact`, `promotion`,
`conversion`, `user`, `ellipsis`; a call with no unique best candidate prints
`ambiguous`, and one with no candidate prints `no match`.
