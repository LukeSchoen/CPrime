# the pp corpus

Inputs for the Phase 1 gates.  `tests/golden/pp/**` will hold the reviewed
oracle output for `cprime -E` (G1.1) and `tests/golden/tokens/**` the token
stream for `cprime -E -tokens` (G1.2), produced from an authorized reference and
reviewed by hand before they are frozen.

The corpus exercises preprocessing behavior and is compared through the
preprocessor and token gates.
