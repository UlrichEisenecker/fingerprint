> **CI probe artifact — captured verbatim.** Produced by `scripts/probe-cxx23.sh --markdown` in the
> *C++23 health check* workflow, run 1, dispatched manually on 2026-12-06. Nothing below this line is
> edited. Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.

# C++23 capability probe — Linux / GCC + libstdc++

Probed on 2026-12-06 12:31 UTC · run `1`

```
g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
Copyright (C) 2023 Free Software Foundation, Inc.
```

### g++
version: g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
__cplusplus with -std=c++23: 202100 | probed: 2026-12-06
| feature | level | standard | result |
|---|---|---|---|
| `to_underlying` | required | C++23 library | supported |
| `ranges_all_of` | required | C++20 library (used) | supported |
| `ranges_contains` | optional | C++23 library | supported |
| `monadic_optional` | optional | C++23 library | supported |
| `expected` | optional | C++23 library (not adopted: needs libstdc++ >= 14) | supported |
| `print` | optional | C++23 library (not adopted: needs libstdc++ >= 15) | MISSING |
| `flat_map` | optional | C++23 library | MISSING |
| `if_consteval` | optional | C++23 language | supported |
| `assume_attribute` | optional | C++23 language (placement differs) | supported |
| `deducing_this` | optional | C++23 language | MISSING |

all REQUIRED features present
