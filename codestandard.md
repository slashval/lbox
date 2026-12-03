# C89 Code Style Guide & Handoff Specification

## 1. Standard & Compiler Targets
* **Language Standard:** Strict ISO/ANSI C89 (`-std=c89`).
* **Compiler Flags:** Must compile cleanly under `gcc -std=c89 -Wall -Wextra -pedantic`.
* **Declarations:** All variable declarations must appear strictly at the top of their enclosing block (before any executable statements).

---

## 2. Comments
* **Zero Comments:** Do not include comments (`/* ... */` or `// ...`) anywhere in the code. Code structure, naming, and spacing must carry all intent.

---

## 3. Indentation, Braces & Vertical Spacing
* **Indentation:** 4 spaces per level. No tabs.
* **Opening Braces:** Same-line opening braces (`{`) for functions, control flow, structs, and enums.
* **Else Clauses:** Cuddled `} else {` on the same line.
* **Block Padding:** Insert a blank line immediately after `{` and immediately before `}` in all multi-line blocks.
* **Logical Grouping:** Separate distinct logical groups of statements with a single blank line.
* **Return Statements:** Separate `return` statements from preceding logic with a blank line.
* **Single-Line Blocks:** Use single-line blocks with inner spaces for short guards and tight one-line loops:
  * `if (!p) { return; }`
  * `for (i = 0; i < n; ++i) { sum += arr[i]; }`

---

## 4. Columnar Alignment & Operators
Align related tokens vertically into columns across consecutive lines:
* **`#include` Directives:** Align header paths to a common column.
* **Variable Declarations:** Align variable names into a column. The pointer asterisk (`*`) hugs the variable name, not the type.
* **Assignments:** Align consecutive `=` operators.
* **Struct Arrow Operator:** Place spaces around `->` (`ptr -> field`) and align the `->` operator across consecutive lines.
* **One-Line `switch`/`case`:** Align `case` labels and their `return` statements into columns.
* **Multi-Line Calls & Expressions:** Align arguments or wrapped operands cleanly under the opening delimiter or operator column.

---

## 5. Naming & Idioms
* **File-Scope Statics:** Prefix all file-scope `static` variables with `g_` (e.g., `static int g_count;`).
* **Local Variables:** Use concise, clear local names (`i`, `n`, `p`, `ctx`, `len`).
* **Loop Increments:** Use prefix increment (`++i`) in loops.

---

## 6. Reference Implementation

```c
#include <stdio.h>
#include <stdlib.h>
#include "engine.h"

static int g_init = 0;

typedef struct {

    int   width;
    int   height;
    char *title;

} Config;

static const char *mode_name(int mode) {

    switch (mode) {

        case 0:  return "wireframe";
        case 1:  return "solid";
        case 2:  return "textured";
        default: return "unknown";

    }

}

int init_config(Config *cfg, int w, int h, char *title) {

    int   i;
    int   total;
    char *name;

    if (!cfg)   { return -1; }
    if (!title) { return -1; }

    cfg -> width  = w;
    cfg -> height = h;
    cfg -> title  = title;

    total = 0;
    name  = title;

    for (i = 0; i < w; ++i) { total += h; }

    if (total > 0) {

        g_init = 1;
        printf("%s: %dx%d (%s)\n",
               name,
               cfg -> width,
               cfg -> height,
               mode_name(1));

    } else {

        g_init = 0;

    }

    return g_init;

}
```

---

## 7. Quick Checklist for Contributors & AI Assistants
* [ ] Zero comments in any source or header file.
* [ ] Strict C89: all declarations at the top of blocks, no C99+ features.
* [ ] 4-space indentation, K&R same-line `{`, cuddled `} else {`.
* [ ] Blank line after `{` and before `}` in every multi-line block.
* [ ] Blank lines between logical sections and before `return`.
* [ ] Single-line guards/loops formatted with inner spaces (`if (!p) { return; }`).
* [ ] Columnar alignment applied to `#include`, declarations (`*` hugging name), `=`, `->`, `switch`/`case`, and wrapped calls.
* [ ] Spaces around `->` (`ptr -> field`).
* [ ] Prefix `++i` in loops, concise locals, `g_` prefix for file-scope statics.