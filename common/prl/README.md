# PRL interface

Header-only, project-level typed interface over the low-level params-lib.
It does not load or store parameters; runtime loading belongs to
`../../libs/prl-manager`.

- `prl-interface.h`: include the complete currently implemented interface.
- `prl-schema.def`: single central registry of subsystem definition files.
- `prl-schema.macro.h`: prepares entry macros, includes the schema and cleans up.
- `prl-types.macro.h`: common `PRL_TYPE_OF(key)`.
- `params/`: parameter types, IDs and typed access macros.

Arrays and constants are intentionally not included yet. Their entry macro
signatures in the processing header are provisional.

Declare parameters in `params/params.def`:
```c
PRL_PARAM(MY_PARAMETER, uint32_t, 0U, 123U)
```
The `.def` files intentionally have no include guards. Include `prl-schema.macro.h` for each processing pass. It has no include guard and provides no-op definitions for missing `PRL_PARAM`, `PRL_ARRAY` and
`PRL_CONST` macros and undefines all three after each pass. Consumers define
only the entry macros they need; inclusion switches remain caller-owned. Use
`PRL_PARAMS_INCLUDE_TYPES` to include custom type headers and
`PRL_PARAMS_INCLUDE_DEPS` for flags/default-value constants.

Include everything with `#include "prl-interface.h"`, or only the parameter
subsystem with `#include "params/params.h"`.

Integration note: the exact installed client header and low-level getter/
setter declarations were not supplied. Verify `<params-lib.h>` and the
function names/signatures assumed in `params/params-access.h`.
