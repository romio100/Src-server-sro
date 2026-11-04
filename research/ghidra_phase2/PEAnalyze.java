import java.io.*;
import java.nio.file.*;
import java.util.*;

public class PEAnalyze {

    static int readLE16(byte[] b, int off) { return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8); }
    static int readLE32(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8) | ((b[off+2] & 0xFF) << 16) | ((b[off+3] & 0xFF) << 24);
    }
    static long readLE64(byte[] b, int off) {
        return (readLE32(b, off) & 0xFFFFFFFFL) | ((long)(readLE32(b, off+4) & 0xFFFFFFFFL) << 32);
    }

    public static void main(String[] args) throws Exception {
        String dllPath = args.length > 0 ? args[0] : "E:/clientjoymax/Silkroad/gfxfilemanager.dll";
        byte[] bytes = Files.readAllBytes(Paths.get(dllPath));
        PrintWriter out = new PrintWriter(new FileWriter("E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/gfx_pe_analysis.txt"));

        out.println("=== PE ANALYSIS: " + dllPath + " ===");
        out.println("File size: " + bytes.length + " bytes");
        out.println("SHA256: 95E1430E34DAE932C4911861818A82CB0A78954D54CA4EC6825402C82DC160B6");
        out.println("");

        // MZ header
        if (bytes[0] != 0x4D || bytes[1] != 0x5A) {
            out.println("Not a PE file (no MZ signature)");
            out.close();
            return;
        }
        int e_lfanew = readLE32(bytes, 0x3C);
        out.println("e_lfanew: 0x" + Integer.toHexString(e_lfanew));

        // PE signature
        if (bytes[e_lfanew] != 'P' || bytes[e_lfanew+1] != 'E' || bytes[e_lfanew+2] != 0 || bytes[e_lfanew+3] != 0) {
            out.println("Invalid PE signature");
            out.close();
            return;
        }

        int coffOffset = e_lfanew + 4;
        short machine = (short) readLE16(bytes, coffOffset);
        short numSections = (short) readLE16(bytes, coffOffset + 2);
        int timeDate = readLE32(bytes, coffOffset + 8);
        short sizeOptHeader = (short) readLE16(bytes, coffOffset + 20);
        short characteristics = (short) readLE16(bytes, coffOffset + 22);

        out.println("Machine: 0x" + Integer.toHexString(machine & 0xFFFF) + " (" + (machine == 0x14C ? "x86 (i386)" : "unknown") + ")");
        out.println("Number of sections: " + numSections);
        out.println("TimeDateStamp: 0x" + Integer.toHexString(timeDate) + " (" + (timeDate == 0 ? "ZEROED - packed/obfuscated" : "normal") + ")");
        out.println("SizeOfOptionalHeader: " + sizeOptHeader);
        out.println("Characteristics: 0x" + Integer.toHexString(characteristics & 0xFFFF));
        out.println("");

        int optHeaderOffset = coffOffset + 24;
        short optMagic = (short) readLE16(bytes, optHeaderOffset);
        boolean isPE32 = (optMagic == 0x10B);
        out.println("Optional magic: 0x" + Integer.toHexString(optMagic & 0xFFFF) + " (" + (isPE32 ? "PE32" : "PE32+") + ")");

        int entryPointRVA;
        long imageBase;
        int numRvaAndSizes;
        int exportDirRVA, importDirRVA;

        if (isPE32) {
            entryPointRVA = readLE32(bytes, optHeaderOffset + 16);
            imageBase = readLE32(bytes, optHeaderOffset + 28);
            numRvaAndSizes = readLE32(bytes, optHeaderOffset + 92);
            exportDirRVA = numRvaAndSizes > 0 ? readLE32(bytes, optHeaderOffset + 96) : 0;
            importDirRVA = numRvaAndSizes > 1 ? readLE32(bytes, optHeaderOffset + 100) : 0;
        } else {
            entryPointRVA = readLE32(bytes, optHeaderOffset + 24);
            imageBase = readLE64(bytes, optHeaderOffset + 28);
            numRvaAndSizes = readLE32(bytes, optHeaderOffset + 108);
            exportDirRVA = numRvaAndSizes > 0 ? readLE32(bytes, optHeaderOffset + 112) : 0;
            importDirRVA = numRvaAndSizes > 1 ? readLE32(bytes, optHeaderOffset + 116) : 0;
        }

        out.println("Entry Point RVA: 0x" + Long.toHexString(entryPointRVA));
        out.println("Image Base: 0x" + Long.toHexString(imageBase));
        out.println("NumberOfRvaAndSizes: " + numRvaAndSizes);
        out.println("Export Directory RVA: 0x" + Integer.toHexString(exportDirRVA));
        out.println("Import Directory RVA: 0x" + Integer.toHexString(importDirRVA));
        out.println("");

        // Section table
        int sectionTableOffset = optHeaderOffset + sizeOptHeader;
        out.println("=== SECTIONS ===");
        List<SectionInfo> sections = new ArrayList<SectionInfo>();
        for (int i = 0; i < numSections; i++) {
            int soff = sectionTableOffset + i * 40;
            String name = new String(bytes, soff, 8).replace("\0", "").trim();
            int virtSize = readLE32(bytes, soff + 8);
            int virtAddr = readLE32(bytes, soff + 12);
            int rawSize = readLE32(bytes, soff + 16);
            int rawPtr = readLE32(bytes, soff + 20);
            int chars = readLE32(bytes, soff + 36);
            sections.add(new SectionInfo(name, virtAddr, virtSize, rawPtr, rawSize, chars));
            out.println("Name: " + name);
            out.println("  VirtualAddress: 0x" + Integer.toHexString(virtAddr));
            out.println("  VirtualSize: 0x" + Integer.toHexString(virtSize) + " (" + virtSize + " bytes)");
            out.println("  RawAddress: 0x" + Integer.toHexString(rawPtr));
            out.println("  RawSize: 0x" + Integer.toHexString(rawSize) + " (" + rawSize + " bytes)");
            out.println("  Characteristics: 0x" + Integer.toHexString(chars));
            out.println("");
        }

        // RVA to offset helper
        java.util.function.Function<Integer, Integer> rvaToOffset = (rva) -> {
            for (SectionInfo s : sections) {
                int vsize = Math.max(s.virtSize, s.rawSize);
                if (rva >= s.virtAddr && rva < s.virtAddr + vsize) {
                    return s.rawPtr + (rva - s.virtAddr);
                }
            }
            // Header region maps 1:1
            if (rva < sectionTableOffset) return rva;
            return -1;
        };

        // Imports
        out.println("=== IMPORTS ===");
        if (importDirRVA != 0) {
            int iidOff = rvaToOffset.apply(importDirRVA);
            if (iidOff >= 0 && iidOff + 20 <= bytes.length) {
                int i = 0;
                while (true) {
                    int d = iidOff + i * 20;
                    if (d + 20 > bytes.length) break;
                    int origFirstThunk = readLE32(bytes, d);
                    int nameRVA = readLE32(bytes, d + 12);
                    int firstThunk = readLE32(bytes, d + 16);
                    if (nameRVA == 0 && firstThunk == 0) break;
                    int nameOff = rvaToOffset.apply(nameRVA);
                    String dllName = (nameOff >= 0) ? readCString(bytes, nameOff) : "UNKNOWN";
                    out.println("DLL[" + i + "]: " + dllName + " (nameRVA=0x" + Integer.toHexString(nameRVA) + ")");

                    // Parse IAT
                    int iatOff = rvaToOffset.apply(firstThunk);
                    if (iatOff >= 0) {
                        int j = 0;
                        while (true) {
                            int thunkOff = iatOff + j * 4;
                            if (thunkOff + 4 > bytes.length) break;
                            int thunk = readLE32(bytes, thunkOff);
                            if (thunk == 0) break;
                            boolean isOrdinal = (thunk & 0x80000000) != 0;
                            if (isOrdinal) {
                                int ordinal = thunk & 0xFFFF;
                                out.println("  [" + j + "] ordinal " + ordinal);
                            } else {
                                int hintOff = rvaToOffset.apply(thunk);
                                String funcName = (hintOff >= 0 && hintOff + 2 < bytes.length) ? readCString(bytes, hintOff + 2) : "UNKNOWN";
                                out.println("  [" + j + "] " + funcName);
                            }
                            j++;
                        }
                    }
                    out.println("");
                    i++;
                }
            } else {
                out.println("Import directory RVA not resolvable");
            }
        } else {
            out.println("No import directory");
        }
        out.println("");

        // Exports
        out.println("=== EXPORTS ===");
        if (exportDirRVA != 0) {
            int edOff = rvaToOffset.apply(exportDirRVA);
            if (edOff >= 0 && edOff + 40 <= bytes.length) {
                int numFunctions = readLE32(bytes, edOff + 20);
                int numNames = readLE32(bytes, edOff + 24);
                int addrOfNames = readLE32(bytes, edOff + 32);
                int addrOfNameOrdinals = readLE32(bytes, edOff + 36);
                out.println("NumberOfFunctions: " + numFunctions);
                out.println("NumberOfNames: " + numNames);

                int aofNamesOff = rvaToOffset.apply(addrOfNames);
                int aofOrdOff = rvaToOffset.apply(addrOfNameOrdinals);
                if (aofNamesOff >= 0 && aofOrdOff >= 0) {
                    for (int n = 0; n < numNames; n++) {
                        int nameRVA = readLE32(bytes, aofNamesOff + n * 4);
                        int nameOff = rvaToOffset.apply(nameRVA);
                        String funcName = (nameOff >= 0) ? readCString(bytes, nameOff) : "UNKNOWN";
                        int ordIdx = readLE16(bytes, aofOrdOff + n * 2);
                        out.println("  [" + n + "] ordinal " + ordIdx + ": " + funcName);
                    }
                }
            }
        } else {
            out.println("No export directory");
        }
        out.println("");

        // Scan for strings
        out.println("=== ALL ASCII STRINGS (>= 4 chars) ===");
        List<StringInfo> strings = scanAsciiStrings(bytes, 4);
        for (StringInfo si : strings) {
            out.println("0x" + Long.toHexString(si.addr) + "  " + si.text);
        }

        out.println("");
        out.println("=== PK2-RELEVANT STRINGS ===");
        String[] pk2Keywords = {"pk2", "joymax", "file manager", ".pk2", "open", "read", "file", "archive",
            "index", "directory", "entry", "extract", "decompress", "decrypt", "compress", "encrypt",
            "createfile", "readfile", "setfilepointer", "getfilesize", "closehandle",
            "zlib", "inflate", "uncompress", "createfile", "writefile"};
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
            int start = Math.max(0, sigIdx - 16);
            int end = Math.min(bytes.length, sigIdx + joyMaxSig.length + 16);
            out.println("Context: " + bytesToHex(bytes, start, end));
        } else {
            out.println("JoyMax signature NOT found in gfxfilemanager.dll");
        }

        out.close();
        System.out.println("PE analysis complete. Output: gfx_pe_analysis.txt");
    }

    static String readCString(byte[] b, int off) {
        StringBuilder sb = new StringBuilder();
        for (int i = off; i < b.length; i++) {
            if (b[i] == 0) break;
            sb.append((char) b[i]);
        }
        return sb.toString();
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

    static class SectionInfo {
        String name; int virtAddr, virtSize, rawPtr, rawSize, chars;
        SectionInfo(String n, int va, int vs, int rp, int rs, int c) {
            name = n; virtAddr = va; virtSize = vs; rawPtr = rp; rawSize = rs; chars = c;
        }
    }

    static class StringInfo {
        long addr; String text;
        StringInfo(long a, String t) { addr = a; text = t; }
    }
}
