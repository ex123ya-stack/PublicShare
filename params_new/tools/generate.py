#!/usr/bin/env python3
"""PRL declarations -> C17 header, image source and a Make/CMake depfile."""
import argparse
import os
import re
from pathlib import Path

ARITY = dict(IMPORT=1, INCLUDE=1, DEPENDS=1, REG_PARAM=4, REG_ARRAY=4, REG_CONST=3)
CLOSE = {'(': ')', '[': ']', '{': '}'}
TOKEN = re.compile(r'''//[^\n]*|/\*.*?\*/|/\*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|[a-zA-Z_]\w*|\s+|.''', re.S)


def directives(path):
    """Split at outer commas only. Leave C expressions to the target compiler."""
    text = path.read_text(encoding="utf-8")
    stack, args, buf = [], [], []
    name = None
    line = 1
    for m in TOKEN.finditer(text):
        token = m.group()
        loc = f"{path}:{line}"
        line += token.count('\n')
        if token in ('"', "'", '/*'):
            raise ValueError(f"{loc}: unterminated literal or comment")
        if token.startswith(('//', '/*')):
            token = ' '
        if not stack:
            if token.isspace():
                continue
            if name is None:
                if token == ';':
                    continue
                if token not in ARITY:
                    raise ValueError(f"{loc}: unknown directive {token}")
                name, start = token, loc
            elif token == '(':
                stack.append(')')
            else:
                raise ValueError(f"{loc}: expected '(' after {name}")
            continue

        if token == '#' or token == '\\':
            raise ValueError(f"{loc}: preprocessor directives and line splicing are unsupported")
        if len(stack) == 1 and token in (',', ')'):
            args.append(''.join(buf).strip())
            buf.clear()
            if token == ')':
                stack.pop()
                if len(args) != ARITY[name] or not all(args):
                    raise ValueError(f"{start}: {name} expects {ARITY[name]} nonempty arguments")
                yield start, name, args
                name, args = None, []
            continue
        if token in CLOSE:
            stack.append(CLOSE[token])
        elif token in ')]}' and stack.pop() != token:
            raise ValueError(f"{loc}: unmatched {token}")
        buf.append(token)
    if name:
        raise ValueError(f"{start}: unfinished {name}")


class Registry:
    def __init__(self):
        self.files = {}
        self.includes = {}
        self.defaults = {}
        self.groups = {k: {} for k in ('PARAM', 'ARRAY', 'CONST')}
        self.active = []
        self.visited = set()

    def visit(self, path, only_consts=False):
        path = path.resolve()
        if path in self.active:
            raise ValueError("cycle: " + " -> ".join(map(str, self.active + [path])))
        if (path, only_consts) in self.visited:
            return
        self.active.append(path)
        if path not in self.files:
            self.files[path] = list(directives(path))
        for loc, op, args in self.files[path]:
            if op in ('INCLUDE', 'IMPORT', 'DEPENDS'):
                if not re.fullmatch(r'"[^"\\\n]+"', args[0]):
                    raise ValueError(f"{loc}: expected quoted path")
                target = (path.parent / args[0][1:-1]).resolve()
                if not target.is_file():
                    raise ValueError(f"{loc}: missing {target}")
                if op == 'INCLUDE':
                    self.includes[target] = None
                else:
                    self.visit(target, only_consts or op == 'DEPENDS')
                continue
            key = args[0]
            if not re.fullmatch('[A-Za-z_][A-Za-z_0-9]*', key):
                raise ValueError(f"{loc}: invalid key {key}")
            kind = op[4:]
            if kind == 'CONST':
                old = self.defaults.get(key)
                if old and old[1] is not args:
                    raise ValueError(f"{loc}: duplicate constant {key}, first at {old[0]}")
                self.defaults[key] = (loc, args)
            if only_consts:
                continue
            group = self.groups[kind]
            if key in group:
                raise ValueError(f"{loc}: duplicate {kind} {key}, first at {group[key][0]}")
            group[key] = (loc, args)
        self.active.pop()
        self.visited.add((path, only_consts))


def header(reg, out):
    yield '#ifndef PRL_GENERATED_H\n#define PRL_GENERATED_H\n#include <stdint.h>'
    for path in reg.includes:
        yield f'#include "{os.path.relpath(path, out)}"'
    for kind, group in reg.groups.items():
        prefix = 'PRL_' + kind
        yield '\nenum {'
        for i, key in enumerate(group):
            yield f'    {prefix}_{key}_ID = {i},'
        yield f'    {prefix}_COUNT = {len(group)}\n}};'
        yield f'#define {prefix}_ID(key) {prefix}_##key##_ID'
        yield f'#define {prefix}_TYPE(key) {prefix}_##key##_T'
        for key, (_, args) in group.items():
            yield f'typedef {args[1]} {prefix}_{key}_T;'
    yield '#define PRL_TYPE_OF(key) PRL_PARAM_TYPE(key)'
    yield '#endif'


def source(reg):
    yield '#include "prl-generated.h"\n#include "params-lib-param-image.h"'
    yield '#define PRL_CONST_DEFAULT(key) PRL_DEFAULT_##key'
    for key, (_, args) in reg.defaults.items():
        yield f'#define PRL_DEFAULT_{key} ({args[2]})'
    for kind in ('CONST', 'ARRAY', 'PARAM'):
        entries = reg.groups[kind]
        if not entries:
            continue
        tag = 'PRL_' + kind
        yield '\ntypedef struct {'
        for k, (_, a) in entries.items():
            suffix = f'[{a[2]}]' if kind == 'ARRAY' else ''
            yield f'    {tag}_{k}_T v_{k}{suffix};'
        yield f'}} {tag}_VALUES_T;'
        if kind == 'CONST':
            for k in entries:
                yield f'_Static_assert(sizeof(PRL_CONST_{k}_T) == 4, "{k}: expected 4 bytes");'
            yield '_Static_assert(sizeof(PRL_CONST_VALUES_T) == PRL_CONST_COUNT * 4U, "const padding");'
        # Only params has a defined on-board image ABI. Other sections are raw defaults.
        if kind != 'PARAM':
            yield f'__attribute__((section(".prl_{kind.lower()}s"), used))'
            yield f'const {tag}_VALUES_T prl_{kind.lower()}s = {{'
            for k, (_, a) in entries.items():
                yield f'    .v_{k} = {a[-1]},'
            yield '};'
            continue
        yield '''typedef struct {
    PRL_PARAMS_IMAGE_HEADER header;
    PRL_PARAM_IMAGE_DESC_T descs[PRL_PARAM_COUNT];
    PRL_PARAM_VALUES_T data;
} PRL_IMAGE_T;

_Static_assert(PRL_PARAM_COUNT <= UINT16_MAX, "too many params");
_Static_assert(_Alignof(PRL_PARAM_VALUES_T) <= 4096, "data alignment");
_Static_assert(sizeof(PRL_IMAGE_T) <= UINT32_MAX, "image too large");'''
        for k, (_, a) in entries.items():
            yield f'_Static_assert(sizeof(PRL_PARAM_{k}_T) <= UINT16_MAX, "{k}: size");'
            yield f'_Static_assert(({a[2]}) == (uint16_t)({a[2]}), "{k}: flags");'
        yield '''__attribute__((section(".prl_params"), used))
const PRL_IMAGE_T prl_params = {
    .header = {
        .magic = PRL_PARAMS_SIGNATURE,
        .desc_count = PRL_PARAM_COUNT,
        .data_align = _Alignof(PRL_PARAM_VALUES_T),
        .desc_offset = offsetof(PRL_IMAGE_T, descs),
        .data_offset = offsetof(PRL_IMAGE_T, data),
        .data_size = sizeof(PRL_PARAM_VALUES_T),
        .crc = 0
    },
    .descs = {'''
        for k, (_, a) in entries.items():
            yield f'        [PRL_PARAM_{k}_ID] = {{offsetof(PRL_PARAM_VALUES_T, v_{k}), sizeof(PRL_PARAM_{k}_T), ({a[2]})}},'
        yield '    },\n    .data = {'
        for k, (_, a) in entries.items():
            yield f'        .v_{k} = {a[3]},'
        yield '    }\n};'


def escape(path):
    return str(path.resolve()).replace('$', '$$').replace('#', r'\#').replace(' ', r'\ ')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--depfile', type=Path)
    opt = parser.parse_args()
    reg = Registry()
    try:
        reg.visit(opt.input)
        out = opt.output.resolve()
        h, c = out / 'prl-generated.h', out / 'prl-image.c'
        dep = opt.depfile or out / 'prl.d'
        out.mkdir(parents=True, exist_ok=True)
        dep.parent.mkdir(parents=True, exist_ok=True)
        inputs = ' '.join(map(escape, reg.files))
        outputs = {h: '\n'.join(header(reg, out)), c: '\n'.join(source(reg)),
                   dep: f'{escape(h)} {escape(c)}: {inputs}'}
        for path, data in outputs.items():
            path.write_text(data + '\n', encoding='utf-8')
        for kind, group in reg.groups.items():
            print(kind, len(group), *list(group)[:10])
    except (OSError, ValueError) as e:
        parser.error(str(e))


if __name__ == '__main__':
    main()
