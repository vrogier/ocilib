#!/usr/bin/env python3
"""
OCILIB proxy layer drift checker.

Verifies that src/ocilib.c (the public API forwarding layer) is consistent
with include/ocilibc/api.h (the public API contract):

  1. Every function declared in api.h has exactly one definition in ocilib.c
  2. No public function is defined in ocilib.c without being declared in api.h
  3. Return types and parameter lists match (whitespace-insensitive)
  4. Pure forwarder bodies invoke the expected OcilibXxx implementation with
     exactly the declared parameter names, in declaration order

Deviations must be explicitly registered below:

  CUSTOM_BODY      - hand-written bodies, checked for presence/signature only
  IMPL_EXCEPTIONS  - per-function impl name and/or forwarded argument overrides

Systematic legacy naming asymmetries (OCI_XxxArrayCreate -> OcilibXxxCreateArray,
OCI_XxxTo/FromText -> OcilibXxxTo/FromString) are accepted automatically.

Exit code is non-zero if any mismatch is found.

Usage:
    python scripts/check_proxy_layer.py
"""

import re
import sys
import os

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
API_HEADER = os.path.join(REPO_ROOT, 'include', 'ocilibc', 'api.h')
PROXY_SOURCE = os.path.join(REPO_ROOT, 'src', 'ocilib.c')

# Public functions whose ocilib.c bodies are hand-written rather than pure
# forwarders. Presence and signature are still verified.
CUSTOM_BODY = {
    # Error accessors are used inside the error machinery itself and
    # deliberately bypass the entry tracing / error-reset ceremony.
    'OCI_ErrorGetString',
    'OCI_ErrorGetMessage',
    'OCI_ErrorGetType',
    'OCI_ErrorGetCategory',
    'OCI_ErrorGetCode',
    'OCI_ErrorGetConnection',
    'OCI_ErrorGetStatement',
    'OCI_ErrorGetRow',
    'OCI_ErrorGetLocation',
    'OCI_GetLastError',
    # Environment lifecycle: creation passes an extra internal mode argument
    # and no environment exists yet for the entry ceremony; destruction and
    # stats are thin direct forwards.
    'OCI_EnvironmentCreate',
    'OCI_EnvironmentFree',
    'OCI_EnvironmentGetStats',
    # Logging configuration: deliberately bypasses the entry/exit trace
    # ceremony - logging the configuration of logging from inside the logging
    # machinery is a recursion trap (see src/log.c).
    'OCI_LogSetConfiguration',
    # Generic handle reflection helper.
    'OCI_HandleGetEnvironment',
    'OCI_HandleGetUserData',
    'OCI_HandleSetUserData',
    # Variadic printf-style wrappers: bodies marshal va_list before forwarding.
    'OCI_ConnectionImmediate',
    'OCI_ConnectionImmediateFormat',
    'OCI_StatementPrepareFormat',
    'OCI_StatementExecuteFormat',
    'OCI_StatementParseFormat',
    'OCI_StatementDescribeFormat',
}

# Per-function deviations from the naming/forwarding conventions:
#   public name -> (impl name or None, forwarded args or None)
# None means "use the default rule" for that aspect.
IMPL_EXCEPTIONS = {
    # Impl name reflects that it returns the message payload.
    'OCI_DequeueGet': ('OcilibDequeueGetMessage', None),
    # The implementation is the unified connection creation engine shared with
    # pool acquisition: standalone creation forwards NULL pool and tag.
    'OCI_ConnectionCreate': (None, ['auth', 'NULL', 'db', 'NULL']),
}


def normalize_ws(text):
    return re.sub(r'\s+', ' ', text).strip()


def normalize_type(text):
    """Normalize a type for comparison: collapse whitespace and spaces around
    '*' so 'const OCI_Char* name' == 'const OCI_Char *name'."""
    text = normalize_ws(text)
    text = re.sub(r'\s*\*\s*', '*', text)
    return text


def split_top_level_commas(text):
    """Split on commas not nested inside parentheses (function pointers)."""
    parts, depth, current = [], 0, []
    for ch in text:
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
        if ch == ',' and depth == 0:
            parts.append(''.join(current))
            current = []
        else:
            current.append(ch)
    if current:
        parts.append(''.join(current))
    return parts


def parse_param(chunk):
    """Extract (type, name) from a single parameter declaration."""
    chunk = normalize_ws(chunk)
    if chunk == '...':
        return ('...', '...')
    m = re.match(r'^(.*?)\b(\w+)(\s*\[[^\]]*\])?\s*$', chunk)
    if not m:
        return (chunk, None)
    return (normalize_type(m.group(1).strip()), m.group(2))


def split_params(params_text):
    """Split a parameter list into (type, name) pairs. [] for void/empty."""
    params_text = params_text.strip()
    if not params_text or params_text == 'void':
        return []
    result = []
    for chunk in split_top_level_commas(params_text):
        chunk = chunk.strip()
        if not chunk or chunk == 'void':
            continue
        result.append(parse_param(chunk))
    return result


def parse_api_header(path):
    """Parse public declarations from api.h.
    Returns dict name -> {'ret', 'params', 'line'}"""
    with open(path, encoding='utf-8') as f:
        content = f.read()

    decls = {}
    # OCI_API is absent on variadic functions (stdcall cannot apply to them);
    # OCI_ATTR_FORMAT may follow the parameter list.
    pattern = re.compile(
        r'OCI_SYM_PUBLIC\s+([\w\s\*]+?)\s+(?:OCI_API\s+)?(OCI_\w+)\s*'
        r'\((.*?)\)\s*(?:OCI_ATTR_FORMAT\s*\([^)]*\)\s*)?;',
        re.DOTALL)
    for m in pattern.finditer(content):
        ret = normalize_type(m.group(1))
        name = m.group(2)
        params = split_params(m.group(3))
        line = content[:m.start()].count('\n') + 1
        if name in decls:
            print(f'WARNING: duplicate declaration of {name} in api.h')
        decls[name] = {'ret': ret, 'params': params, 'line': line}
    return decls


def parse_proxy_source(path):
    """Parse function definitions and their forwarder calls from ocilib.c.
    Returns dict name -> {'ret', 'params', 'line', 'impl', 'impl_args'}"""
    with open(path, encoding='utf-8') as f:
        content = f.read()

    defs = {}
    pattern = re.compile(
        r'^(\w[\w\s\*]*?)\s+(?:OCI_API\s+)?(OCI_\w+)\s*\((.*?)\)\s*\n\{(.*?)\n\}',
        re.DOTALL | re.MULTILINE)
    for m in pattern.finditer(content):
        ret = normalize_type(m.group(1))
        name = m.group(2)
        params = split_params(m.group(3))
        body = m.group(4)
        line = content[:m.start()].count('\n') + 1

        impl, impl_args = None, None
        fm = re.search(r'CALL_IMPL(?:_NO_ARGS)?(?:_E)?\s*\(\s*(\w+)\s*(?:,(.*?))?\)\s*;',
                       body, re.DOTALL)
        if fm:
            impl = fm.group(1)
            args_text = (fm.group(2) or '').strip()
            impl_args = [a.strip() for a in args_text.split(',')] if args_text else []

        if name in defs:
            print(f'WARNING: duplicate definition of {name} in ocilib.c '
                  f'(lines {defs[name]["line"]} and {line})')
        defs[name] = {
            'ret': ret, 'params': params, 'line': line,
            'impl': impl, 'impl_args': impl_args,
        }
    return defs


def candidate_impl_names(public_name):
    """Accepted impl names for a public function, including the systematic
    legacy naming asymmetries."""
    base = 'Ocilib' + public_name[4:]
    names = {base}
    # OCI_XxxArrayCreate/Free -> OcilibXxxCreate/FreeArray
    m = re.match(r'Ocilib(\w+)Array(Create|Free)$', base)
    if m:
        names.add(f'Ocilib{m.group(1)}{m.group(2)}Array')
    # OCI_XxxTo/FromText -> OcilibXxxTo/FromString
    names.add(base.replace('ToText', 'ToString'))
    names.add(base.replace('FromText', 'FromString'))
    return names


def main():
    decls = parse_api_header(API_HEADER)
    defs = parse_proxy_source(PROXY_SOURCE)

    errors = []
    stats = {'forwarders': 0, 'custom': 0}

    for name, decl in sorted(decls.items(), key=lambda kv: kv[1]['line']):
        if name not in defs:
            errors.append(f'MISSING: {name} (api.h line {decl["line"]}) has no '
                          f'definition in ocilib.c')
            continue

        d = defs[name]

        if d['ret'] != decl['ret']:
            errors.append(f'RETTYPE: {name}: api.h returns "{decl["ret"]}" but '
                          f'ocilib.c line {d["line"]} returns "{d["ret"]}"')

        if len(d['params']) != len(decl['params']):
            errors.append(f'PARAMCOUNT: {name}: api.h has {len(decl["params"])} '
                          f'params but ocilib.c line {d["line"]} has '
                          f'{len(d["params"])}')
        else:
            for i, ((dt, dn), (ht, hn)) in enumerate(zip(d['params'], decl['params'])):
                if dt != ht:
                    errors.append(f'PARAMTYPE: {name} param {i+1}: api.h '
                                  f'"{ht}" vs ocilib.c line {d["line"]} "{dt}"')
                if dn != hn and dn is not None and hn is not None:
                    errors.append(f'PARAMNAME: {name} param {i+1}: api.h '
                                  f'"{hn}" vs ocilib.c line {d["line"]} "{dn}"')

        if name in CUSTOM_BODY:
            stats['custom'] += 1
            continue

        if d['impl'] is None:
            errors.append(f'NOTFORWARDER: {name} (ocilib.c line {d["line"]}) is '
                          f'not a pure CALL_IMPL forwarder and is not listed in '
                          f'CUSTOM_BODY')
            continue

        exc_impl, exc_args = IMPL_EXCEPTIONS.get(name, (None, None))

        if exc_impl is not None:
            if d['impl'] != exc_impl:
                errors.append(f'IMPLNAME: {name} forwards to {d["impl"]}, '
                              f'expected {exc_impl} (ocilib.c line {d["line"]})')
        elif d['impl'] not in candidate_impl_names(name):
            errors.append(f'IMPLNAME: {name} forwards to {d["impl"]}, expected '
                          f'Ocilib{name[4:]} (ocilib.c line {d["line"]})')

        param_names = [n for _, n in decl['params']]
        expected_args = exc_args if exc_args is not None else param_names
        if d['impl_args'] != expected_args:
            errors.append(f'ARGS: {name} forwards args {d["impl_args"]}, expected '
                          f'{expected_args} (ocilib.c line {d["line"]})')

        stats['forwarders'] += 1

    for name, d in sorted(defs.items(), key=lambda kv: kv[1]['line']):
        if name not in decls:
            errors.append(f'UNDECLARED: {name} defined in ocilib.c line '
                          f'{d["line"]} but not declared in api.h')

    print(f'api.h declarations  : {len(decls)}')
    print(f'ocilib.c definitions: {len(defs)}')
    print(f'verified forwarders : {stats["forwarders"]}')
    print(f'custom bodies       : {stats["custom"]}')
    print()

    if errors:
        print(f'FAIL: {len(errors)} mismatch(es):')
        for e in errors:
            print(f'  {e}')
        return 1

    print('OK: proxy layer is consistent with api.h')
    return 0


if __name__ == '__main__':
    sys.exit(main())
