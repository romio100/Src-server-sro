import ghidra.app.script.GhidraScript;
import ghidra.program.model.symbol.FunctionIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.listing.CodeUnitIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.SymbolTable;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolType;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBuffer;
import ghidra.program.model.data.DataType;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.plugin.core.decompile.DecompInterface;
import ghidra.app.plugin.core.decompile.DecompileResults;
import ghidra.task.TaskMonitor;
import ghidra.app.util.NullTaskMonitor;

import java.io.PrintWriter;
import java.io.FileWriter;
import java.io.IOException;
import java.util.*;

public class ExtractGfxFunctions extends GhidraScript {

    private PrintWriter out;
    private DecompInterface decomp;
    private TaskMonitor monitor = new NullTaskMonitor();

    @Override
    public void run() throws Exception {
        String outputPath = "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/gfx_function_map.txt";
        out = new PrintWriter(new FileWriter(outputPath));

        decomp = new DecompInterface();
        decomp.openProgram(currentProgram);

        out.println("=== FUNCTION MAP: gfxfilemanager.dll ===");
        out.println("Program: " + currentProgram.getName());
        out.println("Language: " + currentProgram.getLanguageID());
        out.println("");

        FunctionIterator funcIter = currentProgram.getFunctionManager().getFunctions(true);
        List<Function> allFuncs = new ArrayList<Function>();
        while (funcIter.hasNext()) {
            allFuncs.add(funcIter.next());
        }

        out.println("Total functions: " + allFuncs.size());

        List<Function> external = new ArrayList<Function>();
        List<Function> internal = new ArrayList<Function>();
        for (Function f : allFuncs) {
            if (f.isExternal()) external.add(f);
            else internal.add(f);
        }

        out.println("");
        out.println("=== EXTERNAL FUNCTIONS (Imports): " + external.size() + " ===");
        Collections.sort(external, new Comparator<Function>() {
            public int compare(Function a, Function b) {
                return a.getEntryPoint().compareTo(b.getEntryPoint());
            }
        });
        for (Function f : external) {
            out.println(formatAddr(f.getEntryPoint()) + "  " + f.getName());
        }

        out.println("");
        out.println("=== INTERNAL FUNCTIONS: " + internal.size() + " ===");
        Collections.sort(internal, new Comparator<Function>() {
            public int compare(Function a, Function b) {
                return a.getEntryPoint().compareTo(b.getEntryPoint());
            }
        });
        for (Function f : internal) {
            out.println(formatAddr(f.getEntryPoint()) + "  " + f.getName() + "  size=" + f.getBody().getNumAddresses());
        }

        // Strings
        out.println("");
        out.println("=== STRINGS ===");
        SymbolTable symTab = currentProgram.getSymbolTable();
        // Ghidra strings via memory scan is complex; use the string table if available
        // We'll scan memory for ASCII strings >= 4 chars
        Memory mem = currentProgram.getMemory();
        List<StringInfo> strings = scanAsciiStrings(mem, 4);
        for (StringInfo si : strings) {
            out.println(formatAddr(si.addr) + "  " + si.text);
        }

        out.println("");
        out.println("=== PK2-RELEVANT STRINGS ===");
        String[] pk2Keywords = {"pk2", "joymax", "file manager", ".pk2", "open", "readfile", "read_file",
            "createfile", "closehandle", "setfilepointer", "readfile", "getfilesize",
            "archive", "index", "directory", "entry", "extract", "decompress", "decrypt",
            "compress", "encrypt", "zlib", "inflate"};
        for (StringInfo si : strings) {
            String sl = si.text.toLowerCase();
            for (String kw : pk2Keywords) {
                if (sl.contains(kw)) {
                    out.println(formatAddr(si.addr) + "  " + si.text + "  [keyword: " + kw + "]");
                    break;
                }
            }
        }

        // Caller/callee map for PK2-relevant internal functions
        out.println("");
        out.println("=== CALLER/CALLEE MAP (PK2-related functions) ===");
        for (Function f : internal) {
            String nameLower = f.getName().toLowerCase();
            boolean pk2Related = false;
            for (String kw : new String[]{"pk2", "joymax", "file", "archive", "open", "read", "index", "dir", "entry", "extract", "load", "unpack"}) {
                if (nameLower.contains(kw)) { pk2Related = true; break; }
            }
            if (!pk2Related) continue;

            out.println("--- Function: " + formatAddr(f.getEntryPoint()) + " " + f.getName() + " ---");

            // Callers
            out.println("  Callers:");
            Set<String> callers = new TreeSet<String>();
            ReferenceIterator refs = currentProgram.getReferenceManager().getReferencesTo(f.getEntryPoint());
            while (refs.hasNext()) {
                Reference ref = refs.next();
                Function fromFunc = currentProgram.getFunctionManager().getFunctionContaining(ref.getFromAddress());
                if (fromFunc != null) {
                    callers.add(formatAddr(fromFunc.getEntryPoint()) + "  " + fromFunc.getName());
                }
            }
            if (callers.isEmpty()) out.println("    (none)");
            for (String c : callers) out.println("    " + c);

            // Callees (direct CALL instructions)
            out.println("  Callees:");
            Set<String> callees = new TreeSet<String>();
            Listing listing = currentProgram.getListing();
            CodeUnitIterator ci = listing.getInstructions(f.getBody());
            while (ci.hasNext()) {
                Instruction instr = (Instruction) ci.next();
                ReferenceIterator refs2 = currentProgram.getReferenceManager().getReferencesFrom(instr.getAddress());
                while (refs2.hasNext()) {
                    Reference ref = refs2.next();
                    if (ref.getReferenceType().isCall()) {
                        Function toFunc = currentProgram.getFunctionManager().getFunctionContaining(ref.getToAddress());
                        if (toFunc != null) {
                            callees.add(formatAddr(toFunc.getEntryPoint()) + "  " + toFunc.getName());
                        } else {
                            callees.add(formatAddr(ref.getToAddress()) + "  external/unknown");
                        }
                    }
                }
            }
            if (callees.isEmpty()) out.println("    (none)");
            for (String c : callees) out.println("    " + c);

            out.println("");
        }

        // Decompile PK2-relevant functions
        out.println("=== DECOMPILATION (PK2-related functions) ===");
        for (Function f : internal) {
            String nameLower = f.getName().toLowerCase();
            boolean pk2Related = false;
            for (String kw : new String[]{"pk2", "joymax", "file", "archive", "open", "read", "index", "dir", "entry", "extract", "load", "unpack"}) {
                if (nameLower.contains(kw)) { pk2Related = true; break; }
            }
            if (!pk2Related) continue;

            out.println("/* Function: " + formatAddr(f.getEntryPoint()) + " " + f.getName() + " */");
            DecompileResults res = decomp.decompileFunction(f, 60, monitor);
            if (res.decompiledFunction() != null) {
                out.println(res.decompiledFunction().getC());
            } else {
                out.println("  (decompilation failed: " + res.getErrorMessage() + ")");
            }
            out.println("");
        }

        out.close();
        decomp.dispose();
        println("Wrote function map to " + outputPath);
    }

    private String formatAddr(Address addr) {
        String s = addr.toString();
        if (s.startsWith("0x")) return s;
        return s;
    }

    class StringInfo {
        Address addr;
        String text;
        StringInfo(Address a, String t) { addr = a; text = t; }
    }

    private List<StringInfo> scanAsciiStrings(Memory mem, int minLen) {
        List<StringInfo> result = new ArrayList<StringInfo>();
        // Scan each block
        for (Memory.Block block : mem.getBlocks()) {
            if (!block.isRead()) continue;
            long start = block.getStart().getOffset();
            long end = block.getEnd().getOffset();
            MemoryBuffer buf = mem.getBuffer(start, (int)(end - start));
            int i = 0;
            while (i < buf.length()) {
                byte b = buf.getByte(i);
                if (b >= 32 && b <= 126) {
                    int j = i;
                    StringBuilder sb = new StringBuilder();
                    while (j < buf.length()) {
                        byte c = buf.getByte(j);
                        if (c >= 32 && c <= 126) { sb.append((char)c); j++; }
                        else break;
                    }
                    if (sb.length() >= minLen) {
                        result.add(new StringInfo(block.getStart().add(i), sb.toString()));
                    }
                    i = j;
                } else {
                    i++;
                }
            }
            buf.release();
        }
        return result;
    }
}
