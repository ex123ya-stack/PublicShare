# PRL manager

Runtime loader/initializer for the parameter image. This is the manager-side
part of the project layer, not the client-facing typed interface.

## Files
- include/params-lib-param-types.h — parameter scalar types and info.
- include/params-lib-param-image.h — production image header/descriptor ABI.
- src/params-lib-manager.h — manager status masks and entry point.
- src/params-lib-manager-params.c — validation, CRC, allocation, loading, publication.
- src/params-lib-manager-utils.h/.c — file, memory, environment and alignment helpers.
- src/params-lib-param-internal.h — runtime context ABI.

## Initialization
prl_mgr_init_params(path) opens and stats the image, validates header and
section boundaries, verifies CRC, allocates a shared context, loads
descriptors/data, closes the file, then publishes the context using set_envp.
Each descriptor is checked without overflow: offset <= data_size and
size <= data_size - offset; zero-sized descriptors are rejected.
Publication occurs only after successful loading and close. On errors, the
shared region is released and cleanup errors are ORed into the status mask.
Call once from one startup task before clients run.

## Target OSE integration still required
This source has not been built against the target OSE SDK. Define
PRL_MGR_SHARED_MMAP_FLAGS to the real flags that make the region visible to
clients at the published address. Verify mmap/munmap against the target memory
API, and verify OSADDRESS, set_envp, ose_crc32, CRC32_INIT, CRC32_GOOD, PROCESS and include paths.
Also reconcile status values with any existing manager ABI.

The image consists of a 20-byte header, 8-byte descriptors, data and a
4-byte CRC trailer at EOF. Section bounds exclude the trailer. The generator
must append the CRC in the byte order and finalization required by OSE so
that CRC over the complete file equals CRC32_GOOD. This changes the old ABI.
