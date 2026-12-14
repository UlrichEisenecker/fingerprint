<!-- Provenance: authored by locally executed LLMs, instructed and orchestrated by Ulrich
     Eisenecker; vendored from the owner's private copy on 2026-12-10 and anonymised on 2026-12-12 for
     publication: names identifying the code base it was measured from are replaced by neutral
     ones. Rules, section numbering, enforcement tags and measurements are unchanged. Structural claims
     about the measured project's layout (module count, a documented subtree, per-module distributions)
     were removed on 2026-12-14: they describe a layout that does not exist in this repository and could
     mislead a reader here; file-name examples that illustrate a rule were kept. Layout of
     this file is deliberately outside clang-format's FORMAT_SRCS. -->

# FORMATTING GUIDELINES

Coding style for this C++ code base. Layout rules were derived by measuring a legacy code base
of roughly 240 `.cpp` / `.hpp` files; naming and commenting defaults are
**prescriptive** — they define how new code is to be written, not what the legacy corpus contains.

The measured project is deliberately **not named**, and its file, directory and identifier names
are anonymised throughout: each rule is stated so that it can be applied without knowing them.

> **Profile:** `SPECIALIZED` (snake_case + Doxygen defaults) · **Status:** all six open questions resolved by the project owner (§13.1)
> **Companion profile:** a second profile exists describing the same code base *as-is* (camelCase,
> minimal comments, protected teaching wraps). It is not published with this one. Use **one**
> profile per task and say which one; the two differ in §2, §3, §8.1, §9 and §15 only — layout
> rules (§6, §7, §10, §11) are identical. Where this document says "the companion profile", read
> its differences as: `naming_style = corpus`, `comment_mode = minimal`, deliberate sub-80 wraps
> protected via `// clang-format off` / `Exclude:`.

This document has **two consumers** and is structured to serve both:

| Consumer | Reads | Must do |
|---|---|---|
| **Coding agent** (writes code) | §2 profile, §3 naming, §4 initialization, §9 comments, §11 division of labour | Write identifiers, initialisation forms and Doxygen comments correctly *the first time*. Do **not** spend tokens on whitespace/brace layout a formatter can fix. |
| **Config agent** (generates tool configs) | §2 profile, §5–§8, §11, §12 | Emit `.clang-format` / astyle options for everything marked **[F]**; leave **[A]** and **[—]** items out of the config. |

### Normative keywords & enforcement tags

* **MUST / SHOULD / MAY** — requirement strength.
* Every rule carries an enforcement tag:
  * **[F]** — a formatter (clang-format and/or astyle) enforces it; the agent may ignore layout.
  * **[A]** — only the agent can do it (renaming, comments, semantics). A formatter will not do it, or will undo it.
  * **[—]** — no option exists in either tool; needs manual/agent attention and review.

---

## 1. Scope & evidence base

* Reference corpus: **~240 files**, ~18 000 lines. Layout is measured from it; naming/comment defaults here are chosen by the project owner and deliberately differ from most of the corpus (§3, §9).
* **Excluded as non-normative**: three machine-generated files produced by a source-inspection
  tool. They are the *only* files in the corpus using K&R braces and `template<`, which is why the
  brace-style measurement below reads so cleanly. Do not imitate them; do not use them to judge
  formatter fidelity.
* Where the corpus is inconsistent, §12 lists measured frequencies and the resolution adopted here.

### Headline measurements (layout evidence)

| Property | Measurement | Rule |
|---|---|---|
| Indent unit | leading spaces cluster at 3 (3582), 6 (3444), 9 (1880), 12 (721); 79–94 % of indented lines per dir are multiples of 3 | **3 spaces** |
| Tabs | present in only 2 files (one header, one archived template experiment) | **spaces only** |
| Line width | p50 = 19, p90 = 52, p99 = 75; 66 / 17 927 lines exceed 79 (0.37 %) | **80 columns** |
| Brace style | Allman 593 vs K&R 47 — and all 47 are in the three generated files; 239 of ~240 files contain zero K&R braces | **Allman, unconditionally** |
| `} else` on one line | occurs only in the generated files | never |
| Access specifiers | indent 3 (×304), 6 (×31), 9 (×3) — always *class keyword + 3* | indented, not flush |

---

## 2. Configuration profile

All switchable choices live here. A tool-config generator and a coding agent MUST read this table first; everything later in the document refers back to these names.

| Parameter | Values | Default (this profile) | Enforced by |
|---|---|---|---|
| `naming_style` | **`snake_case`** · `corpus` (camelCase / PascalCase) | **`snake_case`** ✅ resolved | **[A]** only (§3) |
| `column_limit` | any integer, e.g. `80`, `100`, `120`; `0` = unlimited | **`80`** ✅ resolved | **[F]** §7, §8 |
| `comment_mode` | `none` · `minimal` · **`doxygen`** | **`doxygen`** ✅ resolved | **[A]** only (§9) |
| `indent_width` | integer | `3` | **[F]** §6 |
| `use_tabs` | `false` or `true` | `false` | **[F]** §6 |
| `comma_spacing` | **`padded`** (`, a`) · `compact` (`,a`) | **`padded`** ✅ resolved | **[F]** partially (§7.3) |
| `brace_style` | fixed: Allman | — | **[F]** §6 |
| `access_modifier_indentation` | fixed: indented one step | — | **[F]** §6.4 |

### 2.1 Resolved project decisions (owner)

| # | Decision | Effect in this profile |
|---|---|---|
| 1 | **Accept clang-format's formatting** → `comma_spacing = padded` | The corpus's compact `,a` (~2083 sites) is *not* preserved; it normalises to `, a`. An astyle config must use `--pad-comma`, never `--unpad-comma`. |
| 2 | **`snake_case` is the default**; camelCase becomes the optional variant | `naming_style = snake_case`. §3 presents Variant B first and fully specified; Variant A (camelCase) remains documented for legacy code and opt-out. New code MUST use snake_case (§3.5). |
| 3 | **`column_limit = 80`** unchanged | Matches the corpus (p99 = 75); pure config change if revisited. |
| 4 | **`comment_mode = doxygen`** as default | §9 leads with the Doxygen conventions and makes them normative; `minimal` and `none` become documented alternatives (§9.3, §9.4). |
| 5 | **Accept colon-spacing deviations** | `class X : public Y` and the constructor-initialiser layout of §10.3 are *not* preserved by excluding files (D10/D11). Agents MUST NOT revert formatter output. |
| 6 | **Sub-80 wraps are incidental → fair game for joining** | No protection machinery. Write to `column_limit`; let the formatter join (§8.1). This is the opposite of the companion profile, which protects teaching layouts. |

*(Interpretation note on decision 4: it was phrased “doxygen should be default for commenting”, which this profile reads as `comment_mode = doxygen`. Decision 3 fixes the column limit at 80 independently.)*

---

## 3. Identifier naming

All name *spelling* rules live here — files, types, functions, variables, members, constants, template parameters and macros alike. Layout of those names is §5–§8.

**Default: Variant B (`snake_case`).** Variant A (camelCase/PascalCase) is retained as the documented alternative for legacy code and for projects that set `naming_style = corpus`. Renaming is **[A]** work — no formatter does it (§11.2).

### 3.1 Category table

| Identifier | **Default: `snake_case` (Variant B)** | Optional: `corpus` (Variant A) | Evidence / notes |
|---|---|---|---|
| Class, struct, enum type | `name_of_identifier_t` — `fraction_t`, `combo_t`, `vehicle_t` | `PascalCase` — `Fraction`, `Combo`, `Vehicle` | Corpus is 297/297 PascalCase; the `_t` suffix in Variant B keeps types distinguishable from objects, which camelCase did implicitly. Collision rule: §3.2(4). |
| Namespace | all-lower, `_` between words — `statistics`, `geometry`, `fraction`, `oid_manager` | identical | Already snake_case in the corpus (14 of 284 declarations: `math_helper`, `booleanclass`, …). No change needed. |
| Function / method | `name_of_identifier` — `add_fuel()`, `remaining_range()`, `resize_items_upwards()` | `camelCase` — `addFuel()`, `remainingRange()` | Corpus: 195 unique camelCase names; only `to_string` plus the implementation helper of one algorithmic translation unit are snake_case (both deliberate, std compatibility). |
| Constructor / destructor | = the declared type name, spelled as in §3.1 row 1 (`fraction_t`) | = class name | Constructors are not independent identifiers; never invent a separate spelling. |
| Operator functions | `operator+`, `operator<<` | unchanged | Not renameable. |
| Local variable, parameter | `name_of_identifier` — `mode_frequency`, `new_label`, `boxtype` | `camelCase` — `modeFrequency`, `newLabel` | 323 declarations measured; short loop indices (`i`, `j`, `n`, `k`) stay single-letter in both variants. |
| Non-static data member | **`m_` + snake_case** — `m_numerator`, `m_base_data`, `m_consumption` | **`m_` + camelCase** — `m_numerator`, `m_items` | 1251 vs 6 occurrences of the `m_` prefix — the strongest convention in the corpus, retained in both variants. Trailing `_` is the common alternative but has zero corpus support (§13.2). |
| Static data member, global / namespace-scope constant | `name_of_identifier` — `separator`, `max_size`, `values_per_line`; **or** `NAME_OF_IDENTIFIER` if the project wants constants visually distinct | `camelCase` — `maxSize`, `valuesPerLine` | The corpus gives **no** distinct constant spelling (`constexpr std::size_t values_per_line { 8 }` was written `valuesPerLine`). If UPPER_SNAKE is adopted, reserve it against macro collisions (§12 D3). |
| Template type parameter | `name_of_identifier` (single letters stay) — `precision`, `element_type`; single letters `T`, `U`, `N` unchanged | `PascalCase` (`Criterion`, `PRECISION`) or UPPER_SNAKE meta-parameters | 120 PascalCase vs 35 UPPER in the corpus; both were accepted. Pick one per project and record it here. |
| Non-type template parameter | single letter / short — `N`, `n`, `m` | unchanged | |
| Enumerator | follow the chosen constant spelling (row 7) | same | Corpus has almost no enums (one header with `False`, `True`); do not infer a rule from it. |
| Macro, include guard | `NAME_OF_IDENTIFIER` — `COMBO_HPP`, `FRACTION_OPERATORS_HPP`, `CATCH_CONFIG_MAIN` | unchanged (already upper-snake) | Guards match the file name exactly in 23/23 headers (§5.2). |
| Type alias (`using X = …`) | `name_of_identifier_t` — `grid_t`, `pin_t`, `ulli_t` | mixed: `Grid`, `Pin`, and `_t`-suffixed forms | Variant B resolves the corpus ambiguity by always using `_t`. |
| Source file | `name_of_identifier.cpp` / `.hpp` — `fraction.hpp`, `math_helper.cpp`, `descriptive_statistics.cpp` | `PascalCase.cpp` — `LegacyGrid.cpp` | ~198 PascalCase vs ~24 snake_case in the corpus. Test files keep their suffixes (`*_ut.cpp`, `unit_tests.cpp`, `bm_*.cpp`). |

### 3.2 Variant B rules (default) in detail

1. Split every camelCase/PascalCase boundary at a lower→upper transition:
   `resizeItemsUpwards` → `resize_items_upwards`; `Fraction` → `fraction_t`.
2. Acronyms are words, not letters: `APIError` → `api_error_t`, `GUI_ErrorReport.cpp` → `gui_error_report.cpp`; keep established spellings (`url`, `cpp`).
3. Numbers stay attached to their word: `modeFrequency2` → `mode_frequency2`.
4. **Collision rule.** If a type name would equal an enclosing namespace or a function in the same scope, keep the `_t` suffix even where it looks redundant (`combo_t` inside `namespace combo`). Never drop the marker that disambiguates.
5. Keep the `m_` prefix on members; do not introduce Hungarian notation; never rename standard-library-visible names (`to_string`, operators).
6. One concept, one spelling: pick either `name_of_identifier` or `NAME_OF_IDENTIFIER` for constants and stay with it (§3.1 row 7).

### 3.3 Worked mapping

Illustrative names only — the shapes are what matter, not which project they came from.

| Legacy (Variant A) | **Default (Variant B)** |
|---|---|
| `class Fraction` / `m_numerator` / `toLongDouble()` | `fraction_t` / `m_numerator` / `to_long_double()` |
| `namespace fraction` | unchanged |
| `void resizeItemsUpwards(Widget* node)` | `void resize_items_upwards(widget* node)` — but third-party names stay untouched (§3.4) |
| `constexpr std::size_t valuesPerLine { 8 }` | `constexpr std::size_t values_per_line { 8 }` |
| `using ulli_t = unsigned long long int;` | unchanged (already conforming) |
| `LegacyGrid.cpp` | `legacy_grid.cpp` |

### 3.4 Third-party names are off-limits **[A]**

Never rename third-party API names — window and widget classes, toolkit headers, colour constants,
test-framework macros such as `REQUIRE`, `TEST_CASE`, `SECTION` — or standard-library entities, even
when converting to Variant B. Wrap them instead.

### 3.5 Scope of the default & migration order **[A]**

* **New files and new identifiers MUST use snake_case.** Mixed spelling inside one file is not allowed; mixing across the project is expected only while a migration pass is in progress.
* Renaming existing identifiers is a dedicated, mechanical commit: rename → recompile → test. Never combine it with reformatting or with documentation work (§15).
* Public API renames ripple to callers and to any build scripts/`#include` paths — check those before renaming a file.

---

## 4. Object creation & initialisation **[A]** / **[—]** — never formatter-enforceable

This section is entirely the coding agent's responsibility: choosing a form is a **semantic** decision. clang-format and astyle only re-space whichever form is already written; they will happily keep a wrong one.

### 4.1 Default: braced initialisation

Objects MUST be created with an initialiser list `{ }`, not parentheses, whenever the braces mean the same thing:

```cpp
std::size_t n { };                    // value-initialised, zero
PRECISION sum { 0.0 };
auto        median { data[n / 2] };
Grid        cells { 3, 5, 7 };        // three elements
Combo       c { 49, 6 };              // base/member init also braced
   : ComboBase { n,k }, ComboExt { n,k,1 }   // corpus form for bases
```

Reasons: no narrowing conversions (compile error instead of silent truncation), no most-vexing-parse, and one uniform spelling. The corpus already leans this way — spaced braced initialisers `{ x }` occur 1279 times against 38 unspaced, and empty ones are written `{ }` (232) rather than `{}` (76).

### 4.2 When parentheses MUST be used

Use `()` **only** where `{}` would select a different constructor or fail to compile. Each case below needs the reason documented — in `comment_mode = doxygen` as a sentence inside the entity's Doxygen block, otherwise as a trailing comment (§9) — so a later reader or agent does not "fix" it into a bug:

| Case | Correct | Wrong, and why |
|---|---|---|
| Count + value for a container (the canonical trap) | `m_items(k, 0)` in the corpus; `std::vector<int> v(3,5);` → three elements of value 5 | `{3,5}` calls the `initializer_list` constructor → **two** elements, 3 and 5 |
| Count only, when intent is size not content | `std::vector<unsigned int> one_dimensional(24);`, as written in the corpus | `{24}` compiles to the same object but reads like "one element with value 24" |
| Narrowing conversion intended | `double d { static_cast<double>(i) };` if a cast is acceptable, else `f(i)` where an explicit narrowing overload exists | braces reject narrowing by design: `int{ 3.5u }` and `std::vector<int>{ 3.5 }` are ill-formed |
| Iterator-pair ranges / nested initialiser lists / ambiguous braced lists | `std::vector<int> v(a.begin(), a.end());` | `{a.begin(), a.end()}` → initializer-list of two iterators, not a range copy |
| Constructor is `explicit` where braces cannot reach (copy-initialisation `T x = …`, deduced returns, aggregate-of-aggregate corners) | use the parenthesised or named form that compiles | `{}` fails to compile — an error, so at least visible |
| Delegating where an `std::initializer_list` overload would win | `std::vector<int> v(1);` for "one element" vs `std::vector<int> w{ 1 };` for "list of one" — spell the intent and document it | silent semantic change |

**Overload-resolution warning:** a class with an `std::initializer_list` constructor *prefers* it. `{}` therefore changes meaning exactly where such a constructor exists; that is the rule of thumb for when to reach for `()`.

### 4.3 Related initialisation rules

* **No default construction followed by assignment** when the type can be initialised directly — declare and initialise in one step (`auto temp { *(values + start) };`, corpus style).
* Members MUST be initialised in the member-initialiser list, not assigned in the constructor body (§10.3); order them as declared.
* Value-initialise with `{ }` (spaced), never `()` or bare `{}` — keeps "explicitly empty" visible. Note clang-format emits `{}`; see §12 D4.
* Prefer `= delete` / `= default` over declaring-then-not-defining.

### 4.4 Review checklist for this section **[A]**

After any code generation, verify: every `T x(...)` is either justified by a row of §4.2 (and documented) or should become `{ }`; no narrowing was silently introduced; no container count/value trap. A formatter run cannot catch any of these.

---

## 5. Source-file structure & ordering **[F]** partially

### 5.1 Skeleton of a header (`comment_mode = doxygen`) **[A]** for the comments, **[F]** for layout

```cpp
/*! \file fraction.hpp
 *
 *  Types and functions related to fractions.
 *
 *  \author Ulrich Eisenecker
 *  \date June 25, 2021
 */

/*! Include guard for fraction.hpp
 */
#ifndef FRACTION_HPP
#define FRACTION_HPP

#include <cstdint> // Because of intmax_t          <- §5.3

/*! Namespace for types and functions related to fractions.
 */
namespace fraction
{
   /*! Represents a fraction as class.
    */
   class Fraction
   {
      public:
         ...
   };
} // namespace fraction                             <- closing comment optional (§12 D5)
#endif // FRACTION_HPP
```

### 5.2 Include guards **[A]** — no formatter support in either tool

> Verified: clang-format has **no** option that generates or rewrites include-guard macros (`--dump-config` lists nothing matching `guard`/`header`). Getting the guard name right is purely the agent's job.

* `#ifndef <NAME>` / `#define <NAME>` … `#endif // <NAME>`.
* `<NAME>` = file name uppercased, dots → `_`: `fraction_operators.hpp` → `FRACTION_OPERATORS_HPP`. Verified exact in 23/23 guarded headers.
* The closing `#endif` MUST carry the guard name as trailing comment (25 occurrences).
* In `doxygen` mode the opening guard also gets a short `/*! … */` block, per the corpus precedent — and write **"guard"**, not the corpus's typo "gard".
* **No** `#pragma once` anywhere in the corpus — do not introduce it.

### 5.3 Includes **[F]** only if sorting is enabled

1. Standard-library headers with `<…>` first, then project headers with `"…"`, separated by one blank line (a helper translation unit includes `<cmath>`, blank line, then its own header).
2. Alphabetical order inside the standard group **is** used in some headers and **not** in others;
   the corpus is split → default `SortIncludes: Never` (§12 D6); enable sorting only as a one-off
   migration commit.
3. Each include MAY carry a trailing `// Because of X` comment (corpus habit, ~40 occurrences).

### 5.4 Declaration order inside a file **[A]**

Forward declarations → class definitions → free functions → `main()` / test cases. The corpus places `using namespace std;` both before and after the first function (one translation unit puts it just above `main`) — either is accepted; prefer function-local or explicit `std::` in headers, and never file-scope `using namespace` in a header (178 occurrences are all in `.cpp`).

---

## 6. Indentation & brace placement **[F]**

### 6.1 Indentation

* **3 spaces per level** (`indent_width = 3`). No tabs; no alignment to columns that are not multiples of 3 except deliberate continuation alignment (§7).
* Continuation lines indent by the same unit unless aligned to an opening bracket (§7.2).

### 6.2 Braces: Allman, always **[F]**

The opening brace of **every** function, class, struct, namespace, control statement and lambda block goes on a line of its own at the *same* indentation as the construct's first line:

```cpp
class combo_ext: public virtual combo_base
{
   public:
      [[nodiscard]] bool next() override
      {
         while (combo_base::next())
         {
            if (!repetitions())
            {
               return true;
            }
         }
         return false;
      }
};
```

* `else` and `catch` start a new line after the closing brace — never `} else`.
* Single statements MUST still be braced (written over four lines). Braces are never omitted: `AllowShortIfStatementsOnASingleLine: false`, `…Loops…: false`, `AllowShortBlocksOnASingleLine: Never`. With astyle this is *enforceable* (`--add-braces` adds missing braces); clang-format has no equivalent, so under clang-format the agent must write every brace (§11.4).
* Empty function body: `{}` on its own line at the construct's indentation (corpus form for constructors with empty bodies):

```cpp
vehicle::vehicle(): m_mileage { 0.0 }
{}
```

  clang-format keeps `{}` on the signature line unless `AllowShortFunctionsOnASingleLine: None`, which then yields an empty pair of lines; neither reproduces the corpus exactly (§12 D4). Accept the formatter's choice.
* A class/struct definition ends `};` — but a control block never does (stray `};` after `if`/`switch` bodies exists in the corpus as a slip; do not reproduce it).

### 6.3 Indentation of nested blocks **[F]**

One step (3 spaces) per nesting level, including for namespaces (§6.5) and `case` labels (§10.6).

### 6.4 Access specifiers **[F]**

Indented **one full step** from the class keyword; members one further step:

```cpp
class vehicle
{
   public:                       // class at 0, access at +3
      double mileage() const     // members at +6
      {
         return m_mileage;
      }
   protected:
      double m_mileage; // km or miles
};
```

clang-format ≥ 15: `IndentAccessModifiers: true` (with `AccessModifierOffset: -3`, a namespace-nested class loses the extra level — verified).

### 6.5 Namespaces **[F]**

Bodies are indented (`NamespaceIndentation: All`). Contents of `namespace internal { … }` mark implementation detail; keep that name for non-public helpers.

---

## 7. Horizontal whitespace & line breaking

### 7.1 Spaces around operators and keywords **[F]**

| Context | Form | Example (corpus) |
|---|---|---|
| Binary/assignment operators | one space each side | `frequency = mode_frequency`, `sum / n` |
| Unary, `++`/`--`, `!` | tight to operand | `++counter`, `!unsorted()` |
| Control keyword + `(` | **one space** — `if (`, `for (`, `while (`, `switch (`, `catch (` | unanimous for `for` (120/120), `switch` (20/20) |
| Function name + `(` | no space | `modes(data)` |
| `sizeof` | **no space** — 22/22 | `sizeof(values)` → `SpaceBeforeParens: ControlStatements` |
| `template <` | one space (134 vs 33, the 33 being generated files) | `template <typename precision = double>` |
| Semicolons in `for` headers | space after each `;`, none before | `for (uint i { }; i < max_size; ++i)` — the corpus's 54 missing-space cases are slips |
| `,` | **one space after** (`comma_spacing = padded`) | `f(a, b)`; clang-format always pads (§12 D1) |
| Braced initialiser | one space inside, and one before `{`: `x { v }` (1279 vs 38) | `auto n { size(data) }`; clang-format: `Cpp11BracedListStyle: false` + `SpaceBeforeCpp11BracedList: true` |
| Lambda capture list | no space before the parameter list — `[&](T x)` (§12 D7) | corpus is split; this profile fixes one form |

### 7.2 Wrapping & alignment **[F]** mostly

* Break only when a line would exceed `column_limit`; do not break earlier than necessary (§8.1).
* Wrapped argument/parameter lists align under the first character after the opening parenthesis:

```cpp
[[nodiscard]] auto generate_random_data(distribution_t&& distribution,
                                        generator_t&& generator,
                                        std::size_t n)
```

  → `AlignAfterOpenBracket: Align`, `BinPackParameters: false`, `BinPackArguments: false`.
* Stream chains break **before** each `<<` and align under the previous one — verified in 241 of 241 continuation lines, the most reliable rule in the corpus:

```cpp
   cout << "Memory used by values: "
        << sizeof(values)
        << endl;
```

* Arithmetic continuations put the operator at the **end** of the line (`… /` then operand). clang-format cannot have leading `<<` and trailing `+` simultaneously — `BreakBeforeBinaryOperators` is all-or-nothing; this profile uses `None` (§12 D9).
* Ternary: break after `?` / `:` with operands aligned (`BreakBeforeTernaryOperators: false`).

### 7.3 Trailing comments **[F]** partially

One space before a trailing `//` is dominant (216 occurrences); grouped comments (include blocks, parallel declarations) are column-aligned by hand — clang-format preserves that only when the line already fits and does not create such alignment itself.

---

## 8. Line length **[F]**

* **`column_limit = 80`.** p99 of measured widths is 75 and only 0.37 % of lines exceed 79, so 80 reproduces the corpus almost exactly.
* Raising it (e.g. 100/120) is a pure config change — no rule here depends on the number except §7.2's "break only when necessary".
* Strings that would exceed the limit are split into adjacent literals, with continuation indented under the first literal:

```cpp
               std::cerr << "combo request with n = 0 and k > 0 is not valid, "
                            "program aborted" << std::endl;
```

* Do not break identifiers or `std::` qualifiers to fit; shorten instead.

### 8.1 Wraps are incidental — no protection **[A]** — decision 6

Unlike the companion profile, this profile treats hand-placed breaks below 80 columns as **incidental**: they carry no information and MAY be joined by the formatter. Consequences:

* Do **not** add `// clang-format off` regions or `Exclude:` globs for layout reasons.
* Write new code to `column_limit`; if a statement fits, write it on one line — do not pre-wrap it "for readability", because the formatter will join it and the next diff will churn.
* If a break genuinely carries meaning (a table-like argument list, an aligned diagnostic), express it in a comment instead of relying on whitespace.

Measured effect of one formatter pass over the ~240 human-written files with the §11.3 config — all accepted as expected churn:

| Effect | Magnitude |
|---|---|
| Files losing hand-placed breaks (lines joined) | **106 files, 327 lines** — largest single file 14 lines, next 11, then three files at 9 each |
| Files gaining extra breaks (padding commas pushes lists past 80) | 76 files, 386 lines |

**This decision presumes clang-format.** astyle never repacks or joins short lines: measured over the same ~240 files it joined **0** lines while clang-format joined 338 in 102 files. Under astyle, legacy pre-wrapped statements stay as they are and keep churning later diffs (§11.4). If a project adopts astyle anyway, §8.1's "write to `column_limit`" rule simply applies only to new code.

---

## 9. Comments & documentation — `comment_mode = doxygen` by default **[A]**

Comment content is invisible to formatters except for indentation/reflow, so this section is entirely agent work. The three modes are mutually exclusive per project (or per directory during a migration).

### 9.1 `doxygen` — **default** in this profile **[A]**

Modelled on the part of the corpus that was already documented this way, extended to every entity.

```cpp
/*! \file fraction.hpp
 *
 *  Types and functions related to fractions.
 *
 *  \author Ulrich Eisenecker
 *  \date June 25, 2021
 */

/*! Namespace for types and functions related to fractions.
 */
namespace fraction
{
   /*! Represents a fraction as class.
    */
   class fraction_t
   {
      public:
         /*! Constructs a normalized fraction_t exemplar
          *  with n for m_numerator and d for m_denominator;
          *  default value for n is 0,
          *  default value for d is 1.
          */
         fraction_t(const std::intmax_t& n = 0, const std::intmax_t& d = 1);

         /*! Returns m_numerator as reference to const.
          *  Return value must not be discarded.
          */
         [[nodiscard]] const std::intmax_t& numerator() const;
      private:
         /*! Holds the numerator of the rational number.
          *  By default, the numerator is initialized to 0.
          */
         std::intmax_t m_numerator { 0 };

         /*! Holds the denominator of the rational number.
          *  By default, the denominator is initialized to 1.
          */
         std::intmax_t m_denominator { 1 };
   };
} // namespace fraction
```

Rules:

* `/*! … */` blocks (not `///`). Opening `/*!` on its own line; continuation lines start with ` *` aligned under the `!`; closing `*/` alone.
* **Every** entity gets a block: file (`\file`, `\author`, `\date`), namespace, class/struct, each member and free function, each data member, each non-trivial macro. Note that this requires one declaration per line (§10.4) — the corpus's `std::intmax_t m_numerator { 0 }, m_denominator { 1 };` split across declarations is legacy form.
* Prose style mirrors the corpus: third person, imperative-ish summaries — "Returns …", "Adds rational numbers a and b and returns result as value." Describe parameters inline rather than with `\param`, unless the project opts into full Doxygen markup; keep `\return` off by default for the same reason.
* Contract information stays in prose where the corpus puts it: `[[nodiscard]]` ⇒ "Return value must not be discarded."; preconditions ⇒ state what is *not* checked — the corpus does this in prose, e.g. a statistics helper documented as assuming its input is sorted and stating plainly that the function does not check it.
* Document **why**, and document exceptions to §4.1: any `()` initialisation from §4.2 gets a sentence naming the reason inside the owning entity's block.
* Keep `\file` names in sync when files are renamed to snake_case (§3.5).
* Doxygen blocks go *above* the entity, never trailing on the same line; trailing `//` remains available for short implementation notes inside function bodies (that is §9.2 style used locally, and it stays permitted).

### 9.2 `minimal` — alternative **[A]**

The corpus default (~95 % of files): one-line file header `// <file> by Ulrich Eisenecker, June 1, 2026`; line comments `//`; block comments `/* … */` for multi-line prose without leading asterisks; trailing comments explain *why* (`double m_mileage; // km or miles`); section markers are short labels (`// Output elements`); no Doxygen commands — `/*!` must not appear.

```cpp
   auto modes(std::ranges::forward_range auto&& data)
   /* This function assumes that the elements of
    * data are sorted in ascending order. This is
    * not checked by the function itself!
    */
```

### 9.3 `none` — alternative **[A]**

No comments at all: no file headers, no `// Because of …`, no Doxygen blocks. Code must be self-describing via §3 naming and §4 initialisation clarity. Formatter settings are unaffected; stripping existing comments is a dedicated pass (clang-format cannot remove them).

### 9.4 Switching modes **[A]**

A mode switch is a content migration, never a formatter run: `none → minimal` needs file headers; `minimal → doxygen` (this profile's default) needs every entity documented and `\file` names matching snake_case files. Document one directory at a time so reviews stay readable.

---

## 10. Construct-specific rules

### 10.1 Templates **[F]** mostly

```cpp
   template <typename precision = double>
   [[nodiscard]] auto calculate_parameters(std::ranges::forward_range auto&& data)
```

* `template <` … `>`; parameters separated by `, `; when wrapping, align under the first parameter and put `>` alone on its own line at the construct's indentation — the corpus form throughout.
* Attributes such as `[[nodiscard]]` precede the declaration on the same line, or on their own line directly above it — both occur; prefer same line.

### 10.2 Lambdas **[A]** for brace choice, **[F]** for layout

Parameter lists and bodies follow §6/§7. This profile fixes: no space after the capture list; `{` on the same line when the lambda fits, Allman otherwise (the corpus is split 40/47 — §12 D7). Short single-expression lambdas stay on one line: `[](auto e) { return e * e; }`.

### 10.3 Classes, members, constructor initialiser lists **[—]** for exact layout

Legacy intent (corpus form):

```cpp
      explicit combo_base(uint n,uint k,uint check = 1):m_n { n },
                                                        m_k { k },
                                                        m_items(k,0)
      {}
```

* The corpus attaches the colon to the closing parenthesis with **no space before** it and puts initialisers one per line aligned under the first. clang-format cannot reproduce this (it emits `) : m_n { n }` and either packs them or breaks with leading commas).
* Base specifiers: the corpus writes `class combo_ext: public virtual combo_base` — no space before the colon, one after (88/88 unanimous). clang-format always writes ` : `.
* ✅ **Decision 5:** formatter output (`) : m_n { n }`, `class X : public Y`) is authoritative. Write naturally; do not attempt the corpus form and never revert formatter output (§12 D10/D11).
* Member order: `public:` interface first, then `protected:`, then `private:` data last. Virtual destructor declared (`virtual ~combo_base() = default;`).
* `override` after the parameter list; `const`/`noexcept` after that.

### 10.4 Declarations **[A]** — one declaration per line

Write **one declarator per statement**. The corpus sometimes splits a multi-name declaration with continuation aligned under the first name (`const uint m_n,` / `m_k;`); clang-format joins such lines into one, and in `comment_mode = doxygen` a shared declaration cannot carry one documentation block per member. One-per-line is therefore mandatory here:

```cpp
      const uint m_n { };
      const uint m_k { };
```

### 10.5 Statements **[F]**

One statement per line; no comma-joined statements (§10.4); `return` with parentheses only when needed for clarity.

### 10.6 `switch` / `case` **[F]** partially

```cpp
                    switch (key)
                    {
                       case KEY_TAB:            // third-party constant
                          focus_next_sibling();
                          break;
                    }
```

* `case` labels indented one step from `switch` (`IndentCaseLabels: true`) — 79/85 measurements.
* No space before the label colon (75 vs 10).
* The corpus indents case bodies by **+5** rather than +3 in 52 of 65 cases, mirroring its hand-typed `else if` habit; no formatter can produce that → normalise to one indent step (§12 D12).

---

## 11. Division of labour: formatter vs coding agent

### 11.1 Leave to the formatter **[F]** — do not spend effort here

Indentation (3 spaces), Allman brace placement, access-specifier indentation, namespace-body indentation, blank-line removal beyond one, trailing whitespace, operator/keyword spacing, comma padding, pointer & reference attachment, braced-initialiser inner spaces, argument-list alignment after an open bracket, stream-chain alignment, `case` label indentation, column-limit-driven wrapping (including joining incidental wraps, §8.1), empty-line collapsing.

### 11.2 Agent only **[A]** / **[—]** — the formatter will not do it (or will undo it)

| Item | Why a formatter cannot help |
|---|---|
| All of §3 naming (`naming_style = snake_case` is **not** automatic) | Renaming changes semantics; no tool renames identifiers safely. This is the single biggest agent task in this profile. |
| All of §4 initialisation form `{}` vs `()` | Semantic choice; formatter preserves whichever is written |
| All of §9 comments (`comment_mode = doxygen`, `\file` blocks, per-entity docs) | Content generation |
| Include *grouping* intent and `// Because of …` notes | Only alphabetical sorting is automatable (§12 D6), and it is off by default |
| Blank line **between** function definitions (corpus: exactly one; 619 occurrences) | clang-format never inserts blank lines, only collapses runs (`MaxEmptyLinesToKeep: 1`) |
| `class X : public Y` / ctor-initialiser colon layout | Moot here — accepted per decision 5. For reference: clang-format always emits ` : `, while astyle preserves the corpus form, so this is the one place where the tool choice changes output (§11.4) |
| Empty braced init `{ }` (vs formatter's `{}`), empty-body `{}` line | No option |
| String-literal splitting, one-declaration-per-line (§10.4) | Formatter joins lines that fit and merges split declarations |

### 11.3 Verified clang-format starting point (clang-format 23.1.5)

```yaml
Language:       Cpp
ColumnLimit:    80            # = column_limit
UseTab:         Never         # = use_tabs
IndentWidth:    3             # = indent_width
ContinuationIndentWidth: 3
IndentAccessModifiers: true   # NOT AccessModifierOffset: -3 (breaks nested classes)
NamespaceIndentation: All
BreakBeforeBraces: Allman
AllowShortIfStatementsOnASingleLine: false
AllowShortLoopsOnASingleLine: false
AllowShortBlocksOnASingleLine: Never
AllowShortCaseLabelsOnASingleLine: false
AllowShortFunctionsOnASingleLine: Empty
AlignAfterOpenBracket: Align      # v23 also accepts the boolean form: true
BinPackArguments: false           # legacy spelling, still honoured in v23 (§11.5)
BinPackParameters: false
AllowAllParametersOfDeclarationOnNextLine: false
PointerAlignment: Left
ReferenceAlignment: Left
SpaceBeforeParens: ControlStatements
SpaceBeforeCpp11BracedList: true
Cpp11BracedListStyle: false
BreakBeforeTernaryOperators: false
BreakBeforeBinaryOperators: None      # §12 D9
IndentCaseLabels: true
MaxEmptyLinesToKeep: 1
SortIncludes: Never           # or CaseSensitive, see §12 D6
ReflowComments: true
```

No `Exclude:` entries and no `// clang-format off` regions — this profile joins incidental wraps (§8.1).

**Gotcha found while testing:** `BasedOnStyle: none` (lowercase) makes clang-format silently apply *nothing* — the file is echoed unchanged with exit status 0. Omit `BasedOnStyle`, or write `None`. Any generator MUST verify by formatting a deliberately mangled snippet, not by trusting a zero-diff run on already-clean files.

Measured fidelity (changed lines after also normalising comma padding away, i.e. excluding §12 D1):

Files are labelled `<f1>`…`<f7>`; their identity is irrelevant to reading the relative churn.

| File | Lines | Changed |
|---|---|---|
| `<f1>` (small helper) | 21 | 2 |
| `<f2>` (small algorithmic) | 31 | 1 |
| `<f3>` (template-heavy header) | 138 | 11 |
| `<f4>` (test suite) | 310 | 20 |
| `<f5>` (header, dense calls) | 95 | 40 |
| `<f6>` (core header) | 174 | 61 |
| `<f7>` (widest API header) | 150 | 116 |

Residual churn is dominated by §12 D1 (commas), D10/D11 (colons) and joined incidental wraps (§8.1). Files heavy in multi-argument calls churn most.

### 11.4 astyle options — **verified on Artistic Style 3.6.29**

```
--style=allman --indent=spaces=3
--indent-classes            # access specifiers +1 level, members +2 (= clang-format IndentAccessModifiers)
--indent-namespaces         # indent namespace bodies   (= NamespaceIndentation: All)
--indent-switches           # case labels indented      (= IndentCaseLabels: true)
--indent-col1-comments
--align-pointer=type        # int* p  (references unsupported — see below)
--pad-oper --pad-header --unpad-paren --pad-comma       # padded commas per decision 1; never --unpad-comma here
--add-braces                # enforces §6.2 "braces never omitted" — clang-format cannot do this
--break-one-line-headers    # splits one-line blocks into Allman form
--max-code-length=80 --break-after-logical --min-conditional-indent=0
--convert-tabs --suffix=none --recursive
```

**Verified behaviour** (option probes plus a ~240-file corpus run):

| Rule | Result |
|---|---|
| Allman braces, 3-space indent, namespace bodies indented | ✅ exact |
| `class` 0 / `public:` +3 / members +6 | ✅ with `--indent-classes`; **without it the specifiers sit flush at class level** (wrong) |
| `case` one step from `switch`, body one further | ✅ with `--indent-switches`; `--indent-cases` had no effect in tests |
| `int* p` pointer attachment | ✅ `--align-pointer=type` |
| `if (` / `for (` padding, operator & comma padding | ✅ `--pad-header --pad-oper --pad-comma` |
| Missing braces added | ✅ `--add-braces` — **no clang-format equivalent** |
| Tabs → spaces; trailing whitespace removed | ✅ |
| Idempotence (second run identical) | ✅ verified on the two densest files |

**Cannot do — the agent must write these:**

* **Reference attachment.** `--align-reference=type` is inert in 3.6.29 (`std::string&s` stays tight, `T &x` stays spaced) and `--align-reference=name` actively worsens it to `T &g()`. Use neither; write `T& x` (§7.1).
* **Braced-init spacing.** astyle never *creates* the corpus form: `std::vector<int>v{1,2}` becomes `v{1, 2}` — no space before `{`, no inner padding. It does **preserve** correct input (`m_n { n }`, `ComboBase { n, k, check }` survive untouched), which matters here because §4.1 mandates braced initialisation: write it right and astyle leaves it alone.
* Constructor-initialiser colon becomes `): m_x { n }` with continuations re-indented to astyle's step (D10) — accepted per decision 5.
* No include sorting, no blank line inserted between function definitions — the rest of §11.2 applies unchanged.
* **It will not join incidental wraps** (§8.1): 0 lines joined corpus-wide vs clang-format's 338.

**Invalid in 3.6.29 — do not use:** `--preserve-breaks` and `--stdin` are not options (they abort with "Invalid Artistic Style options"), and **`--keep-one-line-blocks` must be avoided**: it keeps `if (a) {return;}` inline, contradicting §6.2.

Measured fidelity — changed non-blank lines, raw (commas *not* normalised away):

Same `<f1>`…`<f7>` labels as §11.3.

| File | Lines | clang-format | astyle |
|---|---|---|---|
| `<f1>` | 21 | 2 | **0** |
| `<f2>` | 31 | 1 | **0** |
| `<f3>` | 138 | 29 | **24** |
| `<f4>` | 310 | 64 | **44** |
| `<f5>` | 95 | 40 | **8** |
| `<f6>` | 174 | 49 | **22** |
| `<f7>` | 150 | 130 | **92** |
| **corpus total (~240 files)** | — | 7 399 (7 unchanged) | **4 552 (38 unchanged)** |

astyle changes fewer lines overall, but for *this* profile that is partly a drawback: much of the difference is legacy layout it declines to normalise (§8.1).

### 11.5 clang-format version notes (verified on 23.1.5)

* `BinPackParameters` / `BinPackArguments` still work but are **legacy aliases**; v23 exposes them nested as:
  ```yaml
  PackParameters: { BinPack: OnePerLine }
  PackArguments:  { BinPack: OnePerLine }
  ```
  Unknown enum values there (e.g. `Never`, `Always`) are rejected with a parse error, so do not guess — test.
* `AlignAfterOpenBracket` is now boolean (`true`); the old enum spellings (`Align`, `DontAlign`) are still accepted.
* v23 adds `BreakAfterOpenBracketFunction/If/Loop/Switch/BracedList`. Leave them at their defaults: with the config of §11.3 a long signature already breaks one parameter per line **aligned under the opening parenthesis**, byte-identical to the corpus on its widest API header. Forcing break-after-paren instead produced mis-aligned output in testing — do not enable them.
* With `BreakBeforeBraces: Allman`, clang-format appends a closing comment to namespaces (`} // namespace ns`), which the corpus does only 4 times. Accepted provisionally (§13.2, D5); there is no option to suppress it other than writing the comment yourself.

---

## 12. Corpus inconsistencies & resolutions

| ID | Question | Evidence | Resolution in this profile |
|---|---|---|---|
| **D1** | Space after comma? | no-space 2083 vs space 428 (≈83 % compact), unevenly distributed | ✅ **RESOLVED — `padded`.** clang-format's behaviour accepted; legacy compact commas normalise on the first formatter run. |
| **D2** | Member prefix under snake_case? | `m_` + camelCase 1251 vs 6 snake; no trailing-`_` anywhere | Keep `m_` (`m_numerator`, `m_base_data`). Trailing `_` has zero corpus support; revisit only on request (§13.2). |
| **D3** | Spelling for constants? | none distinct — `maxSize`, `valuesPerLine`, `separator` are camelCase; UPPER_SNAKE used only by macros/template params | Default: lower snake_case per §3.1 row 7. UPPER_SNAKE is available as a project choice, but then reserve it against macro collisions. |
| **D4** | `{ }` vs `{}`; empty body line | corpus prefers `{ }` (232) and `{}` on its own line; formatter emits `{}` inline / two lines | Accept the formatter's output; do not fight it. The agent still writes `{ }` for value-initialisation since that spelling survives. |
| **D5** | `} // end namespace X`? | only 4 occurrences vs ~280 namespaces | Provisional: accept clang-format's `} // namespace x`; if used by hand, keep one form (`} // namespace fraction`). |
| **D6** | Sort includes? | sorted in some headers, unsorted in others (split roughly evenly) | Default `Never`; enable sorting only as a one-off migration commit. |
| **D7** | Lambda brace & capture spacing | body brace same-line 40 vs next-line 47; `[&] (` vs `[&](` both used | Fixed by this profile: no space after the capture list; `{` on the same line when the lambda fits, Allman otherwise. Not formatter-decidable beyond `AllowShortLambdasOnASingleLine`. |
| **D8** | Author wraps below 80 columns | e.g. `cout << "Memory used by values: "` chain that would fit; 106 files / 327 lines affected (§8.1) | ✅ **RESOLVED — incidental.** No protection; the formatter joins them and new code must not pre-wrap. The companion profile protects these instead. |
| **D9** | Leading vs trailing binary operators | streams lead (`<<`, 241/241 aligned); arithmetic trails | One knob only. `BreakBeforeBinaryOperators: None` (operators trail), with short stream chains left on one line by the formatter. |
| **D10** | Constructor-initialiser layout | corpus `):m_n { n },` one-per-line aligned; formatter cannot match | ✅ **RESOLVED — accept formatter output**, no file exclusions. Agents must not revert it. |
| **D11** | Inheritance colon spacing | `class X: public Y` 88/88 — unanimous and distinctive | ✅ **RESOLVED — accept formatter output** (` : `). Examples in §6 showing the corpus form illustrate intent only. |
| **D12** | `+5` quirks (case bodies, `else if` braces) | case body +5 in 52/65; `else if` brace at +5 in 6/7 | Normalise to one indent step — hand-typing artifacts no formatter can emit. |
| **D13** | Stray `};` after control blocks, missing space after `;` in `for`, tabs in 2 files, trailing whitespace on 254 lines | observed directly in two core files | Slips, not style. Formatter fixes whitespace/tabs; the agent must not reproduce stray semicolons. |
| **D14** | Multi-name declarations split across lines | corpus: `const uint m_n,` / `m_k;`; formatter joins them and Doxygen cannot document members individually | Resolved by §10.4: one declaration per line is mandatory in this profile. |

---

## 13. Decision record

### 13.1 Settled by the project owner (this profile)

| # | Question | Answer | Where it lands |
|---|---|---|---|
| 1 | Comma spacing: clang-format's `, ` or corpus-compact `,`? | **Accept clang-format** → `padded` | §2, §7.3, D1 |
| 2 | `naming_style`: camelCase (corpus) or snake_case? | **snake_case is default**; camelCase optional | §2, §3 (Variant B primary), §3.5 migration |
| 3 | `column_limit`: keep 80 or widen? | **Keep 80** | §2, §8 |
| 4 | `comment_mode` default: minimal / doxygen / none? | **doxygen** | §2, §9.1 (primary), §5.1 skeleton |
| 5 | Preserve distinctive colon spacing by excluding files? | **Accept formatter output** | D10, D11, §10.3 |
| 6 | Are sub-80 wraps deliberate? | **No — incidental; fair game for joining** | §8.1 (no protection), D8, §11.4 |

### 13.2 Remaining minor defaults (adopted provisionally — override if unwanted)

Not part of the six decisions; a default is recorded so no agent has to guess:

* **D5 — namespace closing comment.** Provisional: accept clang-format's `} // namespace x`.
* **D7 — lambda brace & capture spacing.** Fixed by this profile as described above; revisit if it feels wrong in practice.
* **D9 — leading vs trailing binary operators.** Provisional: `None` (operators trail).
* **Member prefix (`m_`) under snake_case.** Provisional: keep `m_`; the trailing-underscore convention has no corpus support (§12 D2).
* **Constant spelling.** Provisional: lower snake_case, i.e. constants are not visually distinct from variables (§12 D3).

---

## 14. Verification checklist

Run after any style change; all five must hold before committing.

```sh
# 1. Formatter is actually configured (guards against the BasedOnStyle trap of §11.3)
printf 'namespace n{class C:public B{public:int f(int a,int b){if(a>b){return g(a,b);}return 0;}};}\n' \
  | clang-format --style=file | head -4          # must show Allman + 3-space indent

# 2. No tabs, no trailing whitespace introduced
grep -rl $'\t' --include='*.cpp' --include='*.hpp' . ; grep -rn ' $' --include='*.cpp' . | head

# 3. Column limit respected (long string literals are the usual exception)
awk 'length > 80 { print FILENAME":"FNR }' $(git ls-files '*.cpp' '*.hpp') | head

# 4. Idempotence: a second formatter run must change nothing
clang-format --dry-run --Werror $(git ls-files '*.cpp' '*.hpp')

# 5. No layout-protection markers exist in this profile (§8.1 / decision 6)
test -z "$(grep -rn 'clang-format off\|Exclude:' --include='*.cpp' --include='*.hpp' .)" && echo OK
```

Then, by inspection (**[A]** items — no tool checks these): identifiers follow §3 snake_case; every object created with `{ }` unless a §4.2 exception is documented (§9.1); `comment_mode = doxygen` honoured file-wide (`/*! \file` header present, one block per entity); one declaration per line (§10.4); exactly one blank line between function definitions.

---

## 15. Adopting this profile — order of operations **[A]**

Three independent passes; keep them in separate commits so each diff is reviewable and revertible.

1. **Format** (mechanical, `column_limit = 80`, padded commas). Expect ~2083 comma sites to change, 106 files to lose incidental breaks (327 lines joined) and 76 files to gain breaks (386 lines). No protection markers. Verify with §14 steps 1–5.
2. **Rename** to snake_case (§3): types get `_t`, functions/variables become lower snake_case, members keep `m_`, files renamed with `\file` and `#include` paths updated. Third-party names untouched (§3.4). Recompile and run the test suites (however they are named in the project) before continuing — renaming is the only pass that can silently break callers.
3. **Document** to `comment_mode = doxygen` (§9.1): add `\file` headers, then per-entity blocks, splitting declarations where needed (§10.4). Do this directory by directory; start from whichever part is already documented this way and treat it as the reference implementation.

Never combine passes: a diff that renames, documents *and* reformats cannot be reviewed, and §14 step 4 (idempotence) becomes meaningless.
