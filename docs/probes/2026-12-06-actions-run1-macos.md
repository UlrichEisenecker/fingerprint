> **CI probe artifact — captured verbatim.** Produced by `scripts/probe-cxx23.sh --markdown` in the
> *C++23 health check* workflow, run 1, dispatched manually on 2026-12-06. Nothing below this line is
> edited. Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.

# C++23 capability probe — macOS / Apple clang + libc++

Probed on 2026-12-06 12:30 UTC · run `1`

```
Apple clang version 17.0.0 (clang-1700.0.13.5)
Target: arm64-apple-darwin24.6.0
```

### clang++
version: Apple clang version 17.0.0 (clang-1700.0.13.5)
__cplusplus with -std=c++23: 202302 | probed: 2026-12-06
| feature | level | standard | result |
|---|---|---|---|
| `to_underlying` | required | C++23 library | supported |
| `ranges_all_of` | required | C++20 library (used) | supported |
| `ranges_contains` | optional | C++23 library | supported |
| `monadic_optional` | optional | C++23 library | supported |
| `expected` | optional | C++23 library (not adopted: needs libstdc++ >= 14) | supported |
| `print` | optional | C++23 library (not adopted: needs libstdc++ >= 15) | supported |
| `flat_map` | optional | C++23 library | MISSING |
| `if_consteval` | optional | C++23 language | supported |
| `assume_attribute` | optional | C++23 language (placement differs) | supported |
| `deducing_this` | optional | C++23 language | supported |

all REQUIRED features present
