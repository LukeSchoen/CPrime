# C++17 compatibility corpus

The broad C++17 compatibility corpus is separate from the curated behavioral
suite in `tests/cpp`. Its 2,183 pass rows and categorized feature directories
are useful as a coverage census, but they are not a compiler oracle and do not
replace the committed behavior goldens.

The corpus is vendored at `tests/compat/features/`. Gates and census tools read
only this repository; they must not fetch or execute another CPrime checkout.
Keep the imported tree intact:

- preserve every source filename, feature directory, and leading `EXPECT_*`
  metadata line;
- keep the complete corpus rather than a hand-picked subset, so raw counts and
  zero-loss floors remain comparable;
- record future corpus updates, source history, and local modifications here.

## Import provenance

- Source tree: `tasks/C++17Compatibility/tests/features` in the legacy CPrime
  checkout at commit `33431908be193de08e245aa790be77edf0fcdae6`.
- Source Git tree: `aaa473f32886a243aacf92d9e03490e318efc790`.
- History: all corpus commits in that history are authored by `alinagomez`.
  The source task brief required cases written in-tree and excluded another
  project's test files, diagnostic text, and license.
- Imported content: the complete 2,621-file tracked tree: 2,565 `.cpp`, 21
  `.c`, 23 `.h`, and 12 `README.txt` files in 26 feature directories. It
  includes 2,183 pass rows.
- License: the legacy checkout had a repository-level GPL-3.0 license. The
  corpus was imported at the repository owner's direction for this
  MIT-licensed repository.
- Local modifications: none to imported test content. One ignored, generated
  `.exe` existed in the legacy working tree but was not in the source Git tree
  and was not imported. No binary files are vendored.
- Known gap: two pass rows (`Namespaces/pass/test_using_overload_address.cpp`
  and `Namespaces/pass/test_using_overload_redeclaration.cpp`) include
  `../../../integration/...` provider files. The `tests/integration` tree was
  outside the imported `tests/features` source tree, so those two rows cannot
  compile or link until the providers are vendored with provenance.

`-Gate cpp` remains the correctness gate: each local behavior program is
compiled, linked, run, and compared with its committed output and exit golden.
`tools/cppcensus.ps1` is the broader discovery census: each row records compile
and link coverage and optional runtime metadata.
