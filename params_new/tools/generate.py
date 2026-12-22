#!/usr/bin/env python3
"""PRL PARAM registrations -> C17. The C preprocessor splits and quotes arguments."""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

# Stringification keeps type, flags and initializer tokens for the C compiler.
# Only parentheses group macro arguments. The variadic tail captures brace lists.
PRELUDE = r'''
#define IMPORT(p) PRL_RECORD ["IMPORT",__LINE__,#p]
#define INCLUDE(p) PRL_RECORD ["INCLUDE",__LINE__,#p]
#define DEPENDS(p) PRL_RECORD ["DEPENDS",__LINE__,#p]
#define REG_PARAM(k,t,f,...) PRL_RECORD ["REG_PARAM",__LINE__,#k,#t,#f,#__VA_ARGS__]
'''


def directives(path, cc):
    source = PRELUDE + '#line 1 ' + json.dumps(str(path), ensure_ascii=False) + '\n'
    source += path.read_text(encoding='utf-8-sig') + '\n'
    cmd = shlex.split(cc) + ['-E', '-P', '-x', 'c', '-std=c17', '-Werror', '-nostdinc', '-']
    proc = subprocess.run(cmd, input=source, cwd=path.parent, encoding='utf-8',
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if proc.returncode:
        raise ValueError(proc.stderr.strip())

    # Decode the records, never split C text on commas or newlines.
    decoder = json.JSONDecoder()
    text = proc.stdout
    pos = 0
    while pos < len(text):
        if text[pos].isspace() or text[pos] == ';':
            pos += 1
            continue
        if not text.startswith("PRL_RECORD", pos):
            raise ValueError(f'{path}: unexpected input: {text[pos:pos+60]!r}')
        pos += len("PRL_RECORD")
        while pos < len(text) and text[pos].isspace():
            pos += 1
        try:
            record, pos = decoder.raw_decode(text, pos)
        except ValueError:
            raise ValueError(f'{path}: unexpected input: {text[pos:pos+60]!r}') from None
        if not isinstance(record, list) or len(record) < 3:
            raise ValueError(f'{path}: invalid directive')
        op, line, *args = record
        loc = f'{path}:{line}'
        if op not in ('IMPORT', 'INCLUDE', 'DEPENDS', 'REG_PARAM'):
            raise ValueError(f'{loc}: unsupported directive {op}')
        if len(args) != (4 if op == 'REG_PARAM' else 1) or not all(isinstance(a, str) and a for a in args):
            raise ValueError(f'{loc}: {op} requires nonempty arguments')
        yield loc, op, args


class Registry:
    def __init__(self, cc='cc'):
        self.cc = cc
        self.files = {}
        self.active = []
        self.headers = {'INCLUDE': {}, 'DEPENDS': {}}
        self.params = {}

    def visit(self, path):
        path = path.resolve()
        if path in self.active:
            raise ValueError('import cycle: ' + ' -> '.join(map(str, self.active + [path])))
        if path in self.files:
            return
        self.files[path] = None
        self.active.append(path)
        for loc, op, args in directives(path, self.cc):
            if op == 'REG_PARAM':
                key, typ, flags, default = args
                if not re.fullmatch('[A-Za-z_][A-Za-z_0-9]*', key):
                    raise ValueError(f'{loc}: invalid key {key}')
                if key in self.params:
                    raise ValueError(f'{loc}: duplicate {key}, first at {self.params[key][0]}')
                self.params[key] = (loc, typ, flags, default)
                continue

            if not re.fullmatch(r'"[^"\\\n]+"', args[0]):
                raise ValueError(f'{loc}: expected a quoted path')
            target = (path.parent / args[0][1:-1]).resolve()
            if (target.suffix == '.prl') != (op == 'IMPORT'):
                raise ValueError(f'{loc}: IMPORT takes .prl, INCLUDE and DEPENDS take C headers')
            if not target.is_file():
                raise ValueError(f'{loc}: missing {target}')
            if op == 'IMPORT':
                self.visit(target)
            else:
                self.headers[op][target] = None
        self.active.pop()


def render(reg, out):
    params = reg.params
    if not 1 <= len(params) <= 65535:
        raise ValueError('expected 1..65535 parameters')

    def includes(op):
        return [f'#include "{os.path.relpath(p, out)}"' for p in reg.headers[op]]

    ids = ['#define PRL_PARAM_ID(key) PRL_PARAM_ID_OF_##key', 'enum {']
    types = ['#include <stdint.h>', *includes('INCLUDE'),
             '#define PRL_TYPE_OF(key) PRL_TYPE_OF_##key']
    defaults = ['#include "prl-param-types.h"', *includes('DEPENDS'),
                '#define PRL_DEFAULT_OF(key) PRL_DEFAULT_OF_##key',
                '#define PRL_PARAM_FLAGS(key) PRL_PARAM_FLAGS_OF_##key']
    for i, (key, (_, typ, flags, default)) in enumerate(params.items()):
        ids.append(f'    PRL_PARAM_ID_OF_{key} = {i},')
        types.append(f'typedef {typ} PRL_TYPE_OF_{key};')
        defaults.append(f'#define PRL_PARAM_FLAGS_OF_{key} ({flags})')
        defaults.append(f'#define PRL_DEFAULT_OF_{key} {default}')
    ids.extend([f'    PRL_PARAM_COUNT = {len(params)}', '};'])

    for name, lines in [('ids', ids), ('types', types), ('defaults', defaults)]:
        guard = f'PRL_GENERATED_PARAM_{name.upper()}_H'
        yield f'prl-param-{name}.h', '\n'.join([f'#ifndef {guard}', f'#define {guard}',
                                               *lines, '#endif', ''])
    yield 'prl-param-image.c', image(params)


def image(params):
    # Use concrete names here to avoid expanding a key already defined by a C header.
    fields, checks, descs, values = [], [], [], []
    for key in params:
        typ = f'PRL_TYPE_OF_{key}'
        flags = f'PRL_PARAM_FLAGS_OF_{key}'
        fields.append(f'    {typ} v_{key};')
        checks.append(f'_Static_assert(sizeof({typ}) <= UINT16_MAX, "{key}: size");')
        checks.append(f'_Static_assert({flags} == (uint16_t){flags}, "{key}: flags");')
        descs.append(f'        [PRL_PARAM_ID_OF_{key}] = {{offsetof(PRL_PARAM_VALUES_T, v_{key}), sizeof({typ}), {flags}}},')
        values.append(f'        .v_{key} = PRL_DEFAULT_OF_{key},')
    return '\n'.join(['''#include "params-lib-param-image.h"
#include "prl-param-ids.h"
#include "prl-param-defaults.h"

typedef struct {''', *fields, '''} PRL_PARAM_VALUES_T;

typedef struct {
    PRL_PARAMS_IMAGE_HEADER header;
    PRL_PARAM_IMAGE_DESC_T descs[PRL_PARAM_COUNT];
    PRL_PARAM_VALUES_T data;
} PRL_PARAM_IMAGE_T;

_Static_assert(_Alignof(PRL_PARAM_VALUES_T) <= 4096, "data alignment");
_Static_assert(sizeof(PRL_PARAM_IMAGE_T) <= UINT32_MAX, "image too large");''', *checks, '''
__attribute__((section(".prl_params"), used))
const PRL_PARAM_IMAGE_T prl_params = {
    .header = {
        .magic = PRL_PARAMS_SIGNATURE,
        .desc_count = PRL_PARAM_COUNT,
        .data_align = _Alignof(PRL_PARAM_VALUES_T),
        .desc_offset = offsetof(PRL_PARAM_IMAGE_T, descs),
        .data_offset = offsetof(PRL_PARAM_IMAGE_T, data),
        .data_size = sizeof(PRL_PARAM_VALUES_T),
        .crc = 0
    },
    .descs = {''', *descs, '    },\n    .data = {', *values, '    }\n};\n'])


def escape(path):
    return str(path.resolve()).replace('$', '$$').replace('#', r'\#').replace(' ', r'\ ')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--depfile', type=Path)
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    opt = parser.parse_args()
    try:
        reg = Registry(opt.cc)
        reg.visit(opt.input)
        out = opt.output.resolve()
        outputs = {out / name: data for name, data in render(reg, out)}
        dep = (opt.depfile or out / 'prl.d').resolve()
        targets = ' '.join(map(escape, outputs))
        inputs = ' '.join(map(escape, reg.files))
        if dep in outputs or dep in reg.files:
            raise ValueError('invalid depfile path')
        # Empty fallback rules let Make drop removed imports on the next run.
        outputs[dep] = f'{targets}: {inputs}\n' + ''.join(
            f'{escape(p)}:\n' for p in reg.files if p != opt.input.resolve())
        for path, data in outputs.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile('w', dir=path.parent, encoding='utf8', delete=False) as tmp:
                tmp.write(data)
            os.replace(tmp.name, path)
        print(f'{len(reg.params)} parameters from {len(reg.files)} files')
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
