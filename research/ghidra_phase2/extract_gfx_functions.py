# Ghidra headless script: extract gfxfilemanager.dll function map
# Run: analyzeHeadless <project> <name> -postScript extract_gfx_functions.py
# Outputs function list, imports, exports, strings, callers/callees

from ghidra.app.cmd.function import CreateFunctionCmd
from ghidra.program.model.symbol import SymbolType
from ghidra.program.model.listing import CodeUnit
from ghidra.program.model.address import Address

currentProgram = state.getCurrentProgram()
functionManager = currentProgram.getFunctionManager()
listing = currentProgram.getListing()
symbolTable = currentProgram.getSymbolTable()
refManager = currentProgram.getReferenceManager()
stringTable = currentProgram.getStringTable()

out = []

def get_function_info(func):
    entry = func.getEntryPoint()
    body = func.getBody()
    name = func.getName()
    return {
        'address': str(entry),
        'name': name,
        'size': body.getNumAddresses(),
        'isExternal': func.isExternal(),
        'isThunk': func.isThunk(),
        'callingConvention': str(func.getCallingConvention()),
    }

# Collect all functions
functions = list(functionManager.getFunctions(True))
out.append("=== FUNCTION MAP: gfxfilemanager.dll ===")
out.append("Total functions: %d" % len(functions))
out.append("")

# Separate external and internal
external = [f for f in functions if f.isExternal()]
internal = [f for f in functions if not f.isExternal()]

out.append("External functions (imports): %d" % len(external))
for f in sorted(external, key=lambda x: str(x.getEntryPoint())):
    info = get_function_info(f)
    out.append("  0x%s  %s" % (info['address'].replace('0x',''), info['name']))
out.append("")

out.append("Internal functions: %d" % len(internal))
for f in sorted(internal, key=lambda x: str(x.getEntryPoint())):
    info = get_function_info(f)
    out.append("  0x%s  %s  size=%d" % (info['address'].replace('0x',''), info['name'], info['size']))
out.append("")

# Strings
out.append("=== STRINGS ===")
strings_found = []
if stringTable:
    iter = stringTable.getStrings()
    while iter.hasNext():
        s = iter.next()
        strings_found.append((str(s.getAddress()), s.getString()))
for addr, s in sorted(strings_found):
    out.append("  0x%s  %s" % (addr.replace('0x',''), repr(s)))
out.append("")

# PK2-related strings
out.append("=== PK2-RELEVANT STRINGS ===")
pk2_keywords = ['pk2', 'joymax', 'file manager', 'open', 'read', 'file', 'archive', 'index', 'directory', 'entry', 'extract', 'decompress', 'decrypt', 'compress', 'encrypt']
for addr, s in strings_found:
    sl = s.lower()
    for kw in pk2_keywords:
        if kw in sl:
            out.append("  0x%s  %s  [keyword: %s]" % (addr.replace('0x',''), repr(s), kw))
            break
out.append("")

# Callers/Callees for PK2-relevant internal functions
out.append("=== CALLER/CALLEE MAP ===")
for f in internal:
    name_lower = f.getName().lower()
    is_pk2_related = any(kw in name_lower for kw in ['pk2', 'joymax', 'file', 'archive', 'open', 'read', 'index', 'dir', 'entry', 'extract'])
    if not is_pk2_related:
        continue
    addr = str(f.getEntryPoint())
    out.append("--- Function: 0x%s %s ---" % (addr.replace('0x',''), f.getName()))
    
    # Callers
    out.append("  Callers:")
    refs = refManager.getReferencesTo(f.getEntryPoint())
    caller_set = set()
    while refs.hasNext():
        ref = refs.next()
        from_func = functionManager.getFunctionContaining(ref.getFromAddress())
        if from_func:
            caller_set.add((str(from_func.getEntryPoint()), from_func.getName()))
    for ca, cn in sorted(caller_set):
        out.append("    0x%s  %s" % (ca.replace('0x',''), cn))
    if not caller_set:
        out.append("    (none)")
    
    # Callees
    out.append("  Callees:")
    callee_set = set()
    for instr in listing.getInstructions(f.getBody()):
        for ref in refManager.getReferencesFrom(instr.getAddress()):
            to_func = functionManager.getFunctionContaining(ref.getToAddress())
            if to_func and not to_func.isExternal():
                callee_set.add((str(to_func.getEntryPoint()), to_func.getName()))
            elif ref.getReferenceType().isData() or ref.getReferenceType().isCall():
                pass
    # Also get direct calls via flow
    for ref in refManager.getReferencesTo(f.getEntryPoint()):
        pass
    # Simpler: iterate all instructions, get CALL targets
    callee_set2 = set()
    monitor.setMessage("Analyzing callees for 0x%s" % addr)
    instr_iter = listing.getInstructions(f.getBody())
    while instr_iter.hasNext():
        instr = instr_iter.next()
        for ref in refManager.getReferencesFrom(instr.getAddress()):
            if ref.getReferenceType().isCall():
                to_func = functionManager.getFunctionContaining(ref.getToAddress())
                if to_func:
                    callee_set2.add((str(to_func.getEntryPoint()), to_func.getName()))
                else:
                    callee_set2.add((str(ref.getToAddress()), 'external/unknown'))
    for ca, cn in sorted(callee_set2):
        out.append("    0x%s  %s" % (ca.replace('0x',''), cn))
    if not callee_set2:
        out.append("    (none)")
    out.append("")

output_path = "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/gfx_function_map.txt"
with open(output_path, 'w') as fh:
    fh.write("\n".join(out))
print("Wrote function map to %s" % output_path)
