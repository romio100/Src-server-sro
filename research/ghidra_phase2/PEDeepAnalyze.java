import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.regex.*;

public class PEDeepAnalyze {

    static byte[] bytes;
    static int e_lfanew;
    static int coffOffset;
    static int optHeaderOffset;
    static int sectionTableOffset;
    static short numSections;
    static boolean isPE32;
    static int entryPointRVA;
    static long imageBase;
    static int numRvaAndSizes;
    static int exportDirRVA;
    static int importDirRVA;
    static int sizeOfHeaders;

    static class SectionInfo {
        String name; int virtAddr, virtSize, rawPtr, rawSize, chars;
        SectionInfo(String n, int va, int vs, int rp, int rs, int c) {
            name = n; virtAddr = va; virtSize = vs; rawPtr = rp; rawSize = rs; chars = c;
        }
    }
    static List<SectionInfo> sections = new ArrayList<>();

    public static void main(String[] args) throws Exception {
        String exePath = args.length > 0 ? args[0] : "E:/clientjoymax/Silkroad/sro_client.exe";
        bytes = Files.readAllBytes(Paths.get(exePath));
        PrintWriter out = new PrintWriter(new FileWriter("E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/sro_deep_analysis.txt"));

        out.println("=== DEEP PE ANALYSIS: sro_client.exe ===");
        out.println("File: " + exePath);
        out.println("Size: " + bytes.length + " bytes");
        out.println("SHA256: 360F12D1DA628CE1107D44994C7938BBDD62A53BCB400842EF21506D8FB50C74");
        out.println("");

        parsePEHeaders(out);
        parseSections(out);
        parseImports(out);
        parseExports(out);

        // Search for specific function addresses mentioned in mission
        out.println("");
        out.println("=== TARGET FUNCTION ADDRESS SEARCH ===");
        int[] targetAddrs = {0x00455970, 0x004571d0, 0x00453450, 0x007cc580, 0x005ef570,
                            0x005905f0, 0x005ee820, 0x005eec60, 0x0060a7b0, 0x005bd900,
                            0x00febba0, 0x00feb270, 0x00fea770, 0x00fcf770, 0x00fcde90,
                            0x00dc3600, 0x00d80df0, 0x00d81a70, 0x00d81870, 0x00585f90};
        for (int addr : targetAddrs) {
            int fileOff = rvaToFileOffset(addr);
            out.println("0x" + Integer.toHexString(addr) + " -> file offset 0x" + 
                        (fileOff >= 0 ? Integer.toHexString(fileOff) : "UNRESOLVED"));
            if (fileOff >= 0 && fileOff + 16 <= bytes.length) {
                out.println("  First 16 bytes: " + bytesToHex(bytes, fileOff, fileOff + 16));
                // Check if it looks like function prologue
                byte b0 = bytes[fileOff];
                if (b0 == 0x55) out.println("  Looks like function prologue (push ebp)");
                else if (b0 == (byte)0xE9 || b0 == (byte)0xE8) out.println("  Starts with JMP/CALL");
                else out.println("  First byte: 0x" + Integer.toHexString(b0 & 0xFF));
            }
        }

        // Search for socket-related API patterns
        out.println("");
        out.println("=== NETWORK API SEARCH ===");
        searchForAPIStrings(out, new String[]{"connect", "socket", "send", "recv", "bind", 
                                               "listen", "accept", "closesocket", "WSA",
                                               "gethostbyname", "getaddrinfo", "htons",
                                               "WSAStartup", "WSASocket", "WSAConnect"});

        // Search for PK2-related strings
        out.println("");
        out.println("=== PK2 STRING SEARCH ===");
        searchForAPIStrings(out, new String[]{"JoyMax", ".pk2", "Pak File", "SPackObj",
                                               "CPFileManager", "CFMFile", "IFileManager"});

        out.close();
        System.out.println("Deep analysis complete. Output: sro_deep_analysis.txt");
    }

    static void parsePEHeaders(PrintWriter out) {
        if (bytes[0] != 0x4D || bytes[1] != 0x5A) {
            out.println("Not a PE file");
            return;
        }
        e_lfanew = readLE32(bytes, 0x3C);
        out.println("e_lfanew: 0x" + Integer.toHexString(e_lfanew));

        coffOffset = e_lfanew + 4;
        short machine = (short) readLE16(bytes, coffOffset);
        numSections = (short) readLE16(bytes, coffOffset + 2);
        int timeDate = readLE32(bytes, coffOffset + 8);
        short sizeOptHeader = (short) readLE16(bytes, coffOffset + 20);

        out.println("Machine: 0x" + Integer.toHexString(machine & 0xFFFF) + " (x86)");
        out.println("Number of sections: " + numSections);
        out.println("TimeDateStamp: 0x" + Integer.toHexString(timeDate));
        out.println("SizeOfOptionalHeader: " + sizeOptHeader);

        optHeaderOffset = coffOffset + 24;
        short optMagic = (short) readLE16(bytes, optHeaderOffset);
        isPE32 = (optMagic == 0x10B);
        out.println("Optional magic: 0x" + Integer.toHexString(optMagic & 0xFFFF) + " (" + (isPE32 ? "PE32" : "PE32+") + ")");

        if (isPE32) {
            entryPointRVA = readLE32(bytes, optHeaderOffset + 16);
            imageBase = readLE32(bytes, optHeaderOffset + 28);
            numRvaAndSizes = readLE32(bytes, optHeaderOffset + 92);
            exportDirRVA = numRvaAndSizes > 0 ? readLE32(bytes, optHeaderOffset + 96) : 0;
            importDirRVA = numRvaAndSizes > 1 ? readLE32(bytes, optHeaderOffset + 100) : 0;
            sizeOfHeaders = readLE32(bytes, optHeaderOffset + 60);
        } else {
            entryPointRVA = readLE32(bytes, optHeaderOffset + 24);
            imageBase = readLE64(bytes, optHeaderOffset + 28);
            numRvaAndSizes = readLE32(bytes, optHeaderOffset + 108);
            exportDirRVA = numRvaAndSizes > 0 ? readLE32(bytes, optHeaderOffset + 112) : 0;
            importDirRVA = numRvaAndSizes > 1 ? readLE32(bytes, optHeaderOffset + 116) : 0;
            sizeOfHeaders = readLE32(bytes, optHeaderOffset + 60);
        }

        out.println("Entry Point RVA: 0x" + Integer.toHexString(entryPointRVA));
        out.println("Image Base: 0x" + Long.toHexString(imageBase));
        out.println("SizeOfHeaders: 0x" + Integer.toHexString(sizeOfHeaders));
        out.println("Export Dir RVA: 0x" + Integer.toHexString(exportDirRVA));
        out.println("Import Dir RVA: 0x" + Integer.toHexString(importDirRVA));
        out.println("");
    }

    static void parseSections(PrintWriter out) {
        sectionTableOffset = optHeaderOffset + ((short) readLE16(bytes, coffOffset + 20));
        out.println("=== SECTIONS ===");
        for (int i = 0; i < numSections; i++) {
            int soff = sectionTableOffset + i * 40;
            String name = new String(bytes, soff, 8).replace("\0", "").trim();
            int virtSize = readLE32(bytes, soff + 8);
            int virtAddr = readLE32(bytes, soff + 12);
            int rawSize = readLE32(bytes, soff + 16);
            int rawPtr = readLE32(bytes, soff + 20);
            int chars = readLE32(bytes, soff + 36);
            sections.add(new SectionInfo(name, virtAddr, virtSize, rawPtr, rawSize, chars));
            out.println("Name: " + name + " VA=0x" + Integer.toHexString(virtAddr) + 
                        " VS=0x" + Integer.toHexString(virtSize) + 
                        " RawPtr=0x" + Integer.toHexString(rawPtr) + 
                        " RawSize=0x" + Integer.toHexString(rawSize));
        }
        out.println("");
    }

    static void parseImports(PrintWriter out) {
        out.println("=== IMPORTS ===");
        if (importDirRVA == 0) {
            out.println("No import directory (packed/obfuscated)");
            return;
        }
        int iidOff = rvaToFileOffset(importDirRVA);
        if (iidOff < 0) {
            out.println("Import directory RVA not resolvable");
            return;
        }
        int i = 0;
        while (true) {
            int d = iidOff + i * 20;
            if (d + 20 > bytes.length) break;
            int nameRVA = readLE32(bytes, d + 12);
            int firstThunk = readLE32(bytes, d + 16);
            if (nameRVA == 0 && firstThunk == 0) break;
            int nameOff = rvaToFileOffset(nameRVA);
            String dllName = (nameOff >= 0) ? readCString(bytes, nameOff) : "UNKNOWN";
            out.println("DLL[" + i + "]: " + dllName);
            i++;
        }
        out.println("");
    }

    static void parseExports(PrintWriter out) {
        out.println("=== EXPORTS ===");
        if (exportDirRVA == 0) {
            out.println("No export directory");
            return;
        }
        int edOff = rvaToFileOffset(exportDirRVA);
        if (edOff < 0 || edOff + 40 > bytes.length) {
            out.println("Export directory not resolvable");
            return;
        }
        int numFunctions = readLE32(bytes, edOff + 20);
        int numNames = readLE32(bytes, edOff + 24);
        int addrOfNames = readLE32(bytes, edOff + 32);
        int addrOfNameOrdinals = readLE32(bytes, edOff + 36);
        out.println("NumberOfFunctions: " + numFunctions);
        out.println("NumberOfNames: " + numNames);
        int aofNamesOff = rvaToFileOffset(addrOfNames);
        int aofOrdOff = rvaToFileOffset(addrOfNameOrdinals);
        if (aofNamesOff >= 0 && aofOrdOff >= 0) {
            int limit = Math.min(numNames, 100);
            for (int n = 0; n < limit; n++) {
                int nameRVA = readLE32(bytes, aofNamesOff + n * 4);
                int nameOff = rvaToFileOffset(nameRVA);
                String funcName = (nameOff >= 0) ? readCString(bytes, nameOff) : "UNKNOWN";
                int ordIdx = readLE16(bytes, aofOrdOff + n * 2);
                out.println("  [" + n + "] ordinal " + ordIdx + ": " + funcName);
            }
            if (numNames > 100) out.println("  ... (" + (numNames - 100) + " more)");
        }
        out.println("");
    }

    static int rvaToFileOffset(int rva) {
        for (SectionInfo s : sections) {
            int vsize = Math.max(s.virtSize, s.rawSize);
            if (rva >= s.virtAddr && rva < s.virtAddr + vsize) {
                return s.rawPtr + (rva - s.virtAddr);
            }
        }
        if (rva < sizeOfHeaders) return rva;
        return -1;
    }

    static void searchForAPIStrings(PrintWriter out, String[] apis) {
        for (String api : apis) {
            byte[] apiBytes = api.getBytes();
            int idx = 0;
            int count = 0;
            while ((idx = indexOf(bytes, apiBytes, idx)) >= 0) {
                count++;
                if (count <= 5) {
                    out.println("  Found '" + api + "' at file offset 0x" + Integer.toHexString(idx));
                }
                idx += apiBytes.length;
            }
            if (count > 0) {
                out.println("  Total occurrences of '" + api + "': " + count);
            }
        }
    }

    static int indexOf(byte[] haystack, byte[] needle, int start) {
        for (int i = start; i <= haystack.length - needle.length; i++) {
            boolean found = true;
            for (int j = 0; j < needle.length; j++) {
                if (haystack[i + j] != needle[j]) { found = false; break; }
            }
            if (found) return i;
        }
        return -1;
    }

    static String readCString(byte[] b, int off) {
        StringBuilder sb = new StringBuilder();
        for (int i = off; i < b.length; i++) {
            if (b[i] == 0) break;
            sb.append((char) b[i]);
        }
        return sb.toString();
    }

    static int readLE16(byte[] b, int off) { return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8); }
    static int readLE32(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8) | ((b[off+2] & 0xFF) << 16) | ((b[off+3] & 0xFF) << 24);
    }
    static long readLE64(byte[] b, int off) {
        return (readLE32(b, off) & 0xFFFFFFFFL) | ((long)(readLE32(b, off+4) & 0xFFFFFFFFL) << 32);
    }

    static String bytesToHex(byte[] data, int start, int end) {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++) {
            sb.append(String.format("%02x ", data[i]));
        }
        return sb.toString();
    }
}
