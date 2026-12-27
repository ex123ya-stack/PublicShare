#ifndef PRL_TYPES_MACRO_H
#define PRL_TYPES_MACRO_H

/*
 * Common type lookup for keys declared by the schema.
 * Each subsystem generates PRL_TYPE_OF_<key>.
 */
#define PRL_TYPE_OF(key) PRL_TYPE_OF_##key

#endif /* PRL_TYPES_MACRO_H */
