import ghidra.app.util.importer.MessageLog;
import ghidra.app.util.opinion.LoadSpec;
import ghidra.app.util.opinion.OpinionRegistry;
import ghidra.app.util.opinion.SpecResult;
import ghidra.app.util.bin.ByteProvider;
import ghidra.app.util.bin.ByteArrayByteProvider;
import ghidra.app.util.bin.format.pe.PEHeader;
import ghidra.app.util.bin.format.pe.PEParser;
import ghidra.app.util.bin.format.pe.PESection;
import ghidra.app.util.bin.format.pe.ImportLibrary;
import ghidra.app.util.bin.format.pe.ImportDirectoryEntry;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressFactory;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.CodeUnitIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.SymbolTable;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolType;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBuffer;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.data.DataType;
import ghidra.program.model.data.Pointer;
import ghidra.program.model.data.Structure;
import ghidra.app.plugin.core.decompile.DecompInterface;
import ghidra.app.plugin.core.decompile.DecompileResults;
import ghidra.task.TaskMonitor;
import ghidra.app.util.NullTaskMonitor;
import ghidra.app.util.bin.format.pe.PEExporter;
import ghidra.app.util.bin.format.pe.PEImporter;

import java.io.*;
import java.util.*;
import java.nio.file.*;

public class ExtractGfx {

    private static PrintWriter out;
    private static String projectDir = "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2";
    private static String projectName = "Silkroad_Phase2_Analysis";

    public static void main(String[] args) throws Exception {
        try {
            out = new PrintWriter(new FileWriter("E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/gfx_function_map.txt"));

            // Since we can't easily use Ghidra's ProgramDB from standalone Java,
            // let's do direct binary analysis of gfxfilemanager.dll using PE parsing
            analyzePE("E:/clientjoymax/Silkroad/gfxfilemanager.dll");

            out.close();
            System.out.println("Done. Output written to gfx_function_map.txt");
        } catch (Exception e) {
            e.printStackTrace();
            if (out != null) out.close();
        }
    }

    static void analyzePE(String dllPath) throws Exception {
        byte[] bytes = Files.readAllBytes(Paths.get(dllPath));
        ByteProvider provider = new ByteArrayByteProvider(bytes);
        PEParser peParser = new PEParser(provider, new MessageLog());
        peParser.parse();
        PEHeader peHeader = peParser.getHeader();

        out.println("=== PE ANALYSIS: gfxfilemanager.dll ===");
        out.println("File: " + dllPath);
        out.println("SHA256: 95E1430E34DAE932C4911861818A82CB0A78954D54CA4EC6825402C82DC160B6");
        out.println("");

        // Machine type
        int machine = peHeader.getMachine();
        out.println("Machine: 0x" + Integer.toHexString(machine) + " (" + (machine == 0x14c ? "x86 (i386)" : "unknown") + ")");
        out.println("Number of sections: " + peHeader.getNumberOfSections());
        out.println("TimeDateStamp: 0x" + Long.toHexString(peHeader.getTimeDateStamp()) + " (zeroed - packed?)");
        out.println("SizeOfOptionalHeader: " + peHeader.getSizeOfOptionalHeader());
        out.println("Characteristics: 0x" + Integer.toHexString(peHeader.getCharacteristics()));
        out.println("");

        // Entry point
        long entryPoint = peHeader.getAddressOfEntryPoint();
        out.println("Entry Point RVA: 0x" + Long.toHexString(entryPoint));
        out.println("");

        // Sections
        out.println("=== SECTIONS ===");
        List<PESection> sections = peParser.getSections();
        for (PESection sec : sections) {
            out.println("Name: " + sec.getName());
            out.println("  VirtualAddress: 0x" + Long.toHexString(sec.getVirtualAddress()));
            out.println("  VirtualSize: " + sec.getVirtualSize());
            out.println("  RawAddress: 0x" + Long.toHexString(sec.getPointerToRawData()));
            out.println("  RawSize: " + sec.getSizeOfRawData());
            out.println("  Characteristics: 0x" + Long.toHexString(sec.getCharacteristics()));
            out.println("");
        }

        // Imports
        out.println("=== IMPORTS ===");
        List<ImportLibrary> importLibs = peParser.getImportLibraries();
        if (importLibs != null) {
            for (ImportLibrary lib : importLibs) {
                out.println("DLL: " + lib.getName());
                for (ImportDirectoryEntry entry : lib.getImportDirectoryEntries()) {
                    String funcName = entry.getFunctionName();
                    if (funcName == null) funcName = "ordinal " + entry.getOrdinal();
                    out.println("  IAT: 0x" + Long.toHexString(entry.getAddress()) + "  " + funcName);
                }
                out.println("");
            }
        } else {
            out.println("No import libraries found (packed/obfuscated)");
            out.println("");
        }

        // Exports
        out.println("=== EXPORTS ===");
        try {
            List<String> exports = peParser.getExportFunctionNames();
            if (exports != null) {
                out.println("Total exports: " + exports.size());
                int i = 0;
                for (String exp : exports) {
                    out.println("  ordinal " + i + ": " + exp);
                    i++;
                }
            } else {
                out.println("No exports found");
            }
        } catch (Exception e) {
            out.println("Export parsing error: " + e.getMessage());
        }
        out.println("");

        // Scan for PK2-related strings
        out.println("=== ALL ASCII STRINGS (>= 4 chars) ===");
        List<StringInfo> strings = scanAsciiStrings(bytes);
        for (StringInfo si : strings) {
            out.println("0x" + Long.toHexString(si.addr) + "  " + si.text);
        }

        out.println("");
        out.println("=== PK2-RELEVANT STRINGS ===");
        String[] pk2Keywords = {"pk2", "joymax", "file manager", ".pk2", "open", "read", "file", "archive",
            "index", "directory", "entry", "extract", "decompress", "decrypt", "compress", "encrypt",
            "createfile", "readfile", "setfilepointer", "getfilesize", "closehandle",
            "zlib", "inflate", "uncompress"};
        for (StringInfo si : strings) {
            String sl = si.text.toLowerCase();
            for (String kw : pk2Keywords) {
                if (sl.contains(kw)) {
                    out.println("0x" + Long.toHexString(si.addr) + "  " + si.text + "  [keyword: " + kw + "]");
                    break;
                }
            }
        }

        out.println("");
        out.println("=== JOYMAX SIGNATURE SEARCH ===");
        byte[] joyMaxSig = "JoyMax File Manager!\n".getBytes();
        int sigIdx = indexOf(bytes, joyMaxSig);
        if (sigIdx >= 0) {
            out.println("Found JoyMax signature at file offset: 0x" + Long.toHexString(sigIdx));
            // Show surrounding bytes
            int start = Math.max(0, sigIdx - 16);
            int end = Math.min(bytes.length, sigIdx + joyMaxSig.length + 16);
            out.println("Context: " + bytesToHex(bytes, start, end));
        } else {
            out.println("JoyMax signature NOT found in gfxfilemanager.dll");
        }

            }

    static class StringInfo {
        long addr;
        String text;
        StringInfo(long a, String t) { addr = a; text = t; }
    }

    static List<StringInfo> scanAsciiStrings(byte[] data, int minLen) {
        List<StringInfo> result = new ArrayList<StringInfo>();
        int i = 0;
        while (i < data.length) {
            if (data[i] >= 32 && data[i] <= 126) {
                int j = i;
                StringBuilder sb = new StringBuilder();
                while (j < data.length && data[j] >= 32 && data[j] <= 126) {
                    sb.append((char) data[j]);
                    j++;
                }
                if (sb.length() >= minLen) {
                    result.add(new StringInfo(i, sb.toString()));
                }
                i = j;
            } else {
                i++;
            }
        }
        return result;
    }

    static List<StringInfo> scanAsciiStrings(byte[] data) {
        return scanAsciiStrings(data, 4);
    }

    static int indexOf(byte[] haystack, byte[] needle) {
        for (int i = 0; i <= haystack.length - needle.length; i++) {
            boolean found = true;
            for (int j = 0; j < needle.length; j++) {
                if (haystack[i + j] != needle[j]) { found = false; break; }
            }
            if (found) return i;
        }
        return -1;
    }

    static String bytesToHex(byte[] data, int start, int end) {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++) {
            sb.append(String.format("%02x ", data[i]));
        }
        return sb.toString();
    }
}
