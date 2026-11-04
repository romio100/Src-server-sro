import java.io.*;
import java.util.*;
import java.util.zip.*;

public class PK2RawDeflateValidate {

    public static void main(String[] args) throws Exception {
        if (args.length < 2) {
            System.out.println("Usage: PK2RawDeflateValidate <pk2file> <maxValidations>");
            return;
        }
        String pk2Path = args[0];
        int maxValidations = Integer.parseInt(args[1]);

        PrintWriter log = new PrintWriter(new FileWriter(
            "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/pk2_extract/raw_deflate_log.txt"));

        log.println("=== RAW DEFLATE VALIDATION: " + pk2Path + " ===");
        log.println("");

        long fileSize = new File(pk2Path).length();
        int chunkSize = 1048576;
        int totalSignatures = 0;
        int successful = 0;
        int validated = 0;

        // Raw deflate: no zlib header, just DEFLATE compressed data
        // Try with NOWRAP (raw deflate)
        Inflater rawInflater = new Inflater(true); // true = nowrap

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            byte[] chunk = new byte[chunkSize + 16];
            for (long pos = 0; pos < fileSize && validated < maxValidations; pos += chunkSize) {
                long remaining = fileSize - pos;
                int readLen = (int) Math.min(chunkSize, remaining);
                raf.seek(pos);
                raf.readFully(chunk, 0, readLen);

                for (int i = 0; i < readLen - 2 && validated < maxValidations; i++) {
                    // Look for any byte as potential raw deflate start (harder to identify)
                    // Instead, try at zlib signature positions since those are our best leads
                    if (chunk[i] == 0x78 && (chunk[i+1] == 0x9C || chunk[i+1] == 0x01 || 
                                             chunk[i+1] == 0xDA || chunk[i+1] == 0x5E)) {
                        long absPos = pos + i;
                        totalSignatures++;

                        raf.seek(absPos);
                        byte[] compData = new byte[(int) Math.min(fileSize - absPos, 500000)];
                        int compRead = 0;
                        int toRead;
                        while (compRead < compData.length) {
                            toRead = raf.read(compData, compRead, Math.min(compData.length - compRead, 65536));
                            if (toRead < 0) break;
                            compRead += toRead;
                        }

                        // Try raw deflate (skip 2-byte zlib header)
                        if (compRead >= 2) {
                            try {
                                ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                                Inflater inf = new Inflater(true); // raw deflate
                                inf.setInput(compData, 2, compRead - 2); // skip zlib header
                                byte[] dbuf = new byte[65536];
                                while (!inf.finished()) {
                                    int dread = inf.inflate(dbuf);
                                    if (dread == 0) break;
                                    decompressed.write(dbuf, 0, dread);
                                }
                                inf.end();
                                byte[] decData = decompressed.toByteArray();
                                successful++;
                                validated++;
                                String fileType = identifyFileType(decData);
                                log.println("VALID raw deflate at 0x" + Long.toHexString(absPos) + ":");
                                log.println("  Decompressed size: " + decData.length + " bytes");
                                log.println("  File type: " + (fileType.isEmpty() ? "unknown" : fileType));
                                log.println("  First 32 bytes: " + bytesToHex(decData, 0, Math.min(32, decData.length)));
                                log.println("");
                            } catch (Exception e) {
                                // Try with full data as raw deflate (no header skip)
                                try {
                                    ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                                    Inflater inf = new Inflater(true);
                                    inf.setInput(compData, 0, compRead);
                                    byte[] dbuf = new byte[65536];
                                    while (!inf.finished()) {
                                        int dread = inf.inflate(dbuf);
                                        if (dread == 0) break;
                                        decompressed.write(dbuf, 0, dread);
                                    }
                                    inf.end();
                                    byte[] decData = decompressed.toByteArray();
                                    if (decData.length > 16) {
                                        successful++;
                                        validated++;
                                        String fileType = identifyFileType(decData);
                                        log.println("VALID raw deflate (full) at 0x" + Long.toHexString(absPos) + ":");
                                        log.println("  Decompressed size: " + decData.length + " bytes");
                                        log.println("  File type: " + (fileType.isEmpty() ? "unknown" : fileType));
                                        log.println("  First 32 bytes: " + bytesToHex(decData, 0, Math.min(32, decData.length)));
                                        log.println("");
                                    }
                                } catch (Exception e2) {
                                    // failed
                                }
                            }
                        }
                    }
                }
            }
        }

        log.println("");
        log.println("=== SUMMARY ===");
        log.println("Total zlib signatures checked: " + totalSignatures);
        log.println("Successful raw deflate decompressions: " + successful);
        log.println("Validations performed: " + validated);

        log.close();
        System.out.println("Raw deflate validation complete. " + successful + " valid out of " + totalSignatures + " signatures.");
    }

    static String identifyFileType(byte[] data) {
        if (data.length < 4) return "";
        if (data[0] == 0x4D && data[1] == 0x5A) return "PE executable";
        if (data[0] == 0x89 && data[1] == 0x50 && data[2] == 0x4E && data[3] == 0x47) return "PNG image";
        if (data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) return "JPEG image";
        if (data[0] == 0x47 && data[1] == 0x49 && data[2] == 0x46) return "GIF image";
        if (data[0] == 0x42 && data[1] == 0x4D) return "BMP image";
        if (data[0] == 0x52 && data[1] == 0x49 && data[2] == 0x46 && data[3] == 0x46) return "RIFF/WAV";
        if (data[0] == 0x4F && data[1] == 0x67 && data[2] == 0x47 && data[3] == 0x53) return "OGG media";
        if (data[0] == 0x50 && data[1] == 0x4B && data[2] == 0x03 && data[3] == 0x04) return "ZIP archive";
        if (data[0] == 0x4A && data[1] == 0x6F && data[2] == 0x79 && data[3] == 0x4D) return "PK2 archive";
        int printable = 0;
        for (int i = 0; i < Math.min(data.length, 100); i++) {
            if (data[i] >= 32 && data[i] <= 126) printable++;
        }
        if (printable > 70) return "text";
        return "";
    }

    static String bytesToHex(byte[] data, int start, int end) {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++) {
            sb.append(String.format("%02x ", data[i]));
        }
        return sb.toString().trim();
    }
}
