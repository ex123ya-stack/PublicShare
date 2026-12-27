# prl-interface

Header-only, project-level typed interface over the low-level `params-lib`.

## Contents

- `prl-interface.h` — includes the complete currently implemented interface.
- `prl-schema.def` — the single central registry that includes subsystem `.def` files.
- `prl-types.macro.h` — defines the common `PRL_TYPE_OF(key)` macro.
- `params/` — parameter types, IDs and typed access macros.

Arrays and constants are intentionally not included yet.

## Adding parameters

Add declarations to `params/params.def`:

```c
PRL_PARAM(MY_PARAMETER, uint32_t, 0U, 123U)
```

For custom types, add their header under `#ifdef PRL_PARAMS_INCLUDE_TYPES`.
For flags/default-value macros, add their header under
`#ifdef PRL_PARAMS_INCLUDE_DEPS`.

The `.def` files intentionally have no include guards.

## Use

```c
#include "prl-interface.h"

PRL_TYPE_OF(MY_PARAMETER) value;
PRL_PARAM_GET(MY_PARAMETER, &value);
PRL_PARAM_SET(MY_PARAMETER, &value);
```

Or include only the parameter subsystem:

```c
#include "params/params.h"
```

## CMake

This directory defines an `INTERFACE` target named `prl-interface`.
The parent project must already provide a target named `params-lib`:

```cmake
add_subdirectory(libs/params-lib)
add_subdirectory(prl)

target_link_libraries(my_app PRIVATE prl-interface)
```

## Integration points to verify

The low-level client API declarations were not available when this scaffold
was generated. Before integration, verify in `params/params-access.h`:

- the include name `<params-lib.h>`;
- the low-level getter/setter names and signatures;
- the `prl_param_get_flags()` name and argument order;
- the low-level ID type and status return types.

The X-macro structure and public naming can remain unchanged while those
library-specific declarations are aligned with the actual client API.
