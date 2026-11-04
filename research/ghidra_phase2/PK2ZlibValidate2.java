import java.io.*;
import java.util.*;
import java.util.zip.*;

public class PK2ZlibValidate2 {

    public static void main(String[] args) throws Exception {
        if (args.length < 2) {
            System.out.println("Usage: PK2ZlibValidate2 <pk2file> <maxValidations>");
            return;
        }
        String pk2Path = args[0];
        int maxValidations = Integer.parseInt(args[1]);

        PrintWriter log = new PrintWriter(new FileWriter(
            "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/pk2_extract/zlib_validation_log.txt"));

        log.println("=== ZLIB STREAM VALIDATION: " + pk2Path + " ===");
        log.println("");

        long fileSize = new File(pk2Path).length();
        int chunkSize = 1048576;
        int totalSignatures = 0;
        int successful = 0;
        int failed = 0;
        int validated = 0;

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            byte[] chunk = new byte[chunkSize + 16];
            for (long pos = 0; pos < fileSize && validated < maxValidations; pos += chunkSize) {
                long remaining = fileSize - pos;
                int readLen = (int) Math.min(chunkSize, remaining);
                raf.seek(pos);
                raf.readFully(chunk, 0, readLen);

                for (int i = 0; i < readLen - 2 && validated < maxValidations; i++) {
                    if (chunk[i] == 0x78 && (chunk[i+1] == 0x9C || chunk[i+1] == 0x01 || 
                                             chunk[i+1] == 0xDA || chunk[i+1] == 0x5E)) {
                        long absPos = pos + i;
                        totalSignatures++;

                        // Try decompression
                        raf.seek(absPos);
                        byte[] compData = new byte[(int) Math.min(fileSize - absPos, 500000)];
                        int compRead = 0;
                        int toRead;
                        while (compRead < compData.length) {
                            toRead = raf.read(compData, compRead, Math.min(compData.length - compRead, 65536));
                            if (toRead < 0) break;
                            compRead += toRead;
                        }

                        try {
                            ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                            try (InflaterInputStream iis = new InflaterInputStream(
                                    new ByteArrayInputStream(compData, 0, compRead))) {
                                byte[] dbuf = new byte[65536];
                                int dread;
                                while ((dread = iis.read(dbuf)) > 0) {
                                    decompressed.write(dbuf, 0, dread);
                                }
                            }
                            byte[] decData = decompressed.toByteArray();
                            successful++;
                            validated++;

                            String fileType = identifyFileType(decData);
                            log.println("VALID stream at 0x" + Long.toHexString(absPos) + ":");
                            log.println("  Compressed bytes available: " + compRead);
                            log.println("  Decompressed size: " + decData.length + " bytes");
                            log.println("  File type: " + (fileType.isEmpty() ? "unknown" : fileType));
                            log.println("  First 32 bytes: " + bytesToHex(decData, 0, Math.min(32, decData.length)));
                            log.println("");
                        } catch (Exception e) {
                            failed++;
                        }
                    }
                }
            }
        }

        log.println("");
        log.println("=== SUMMARY ===");
        log.println("Total zlib signatures found: " + totalSignatures);
        log.println("Successful decompressions: " + successful);
        log.println("Failed decompressions: " + failed);
        log.println("Validations performed: " + validated);

        log.close();
        System.out.println("Validation complete. " + successful + " valid streams out of " + totalSignatures + " signatures.");
        System.out.println("Log: pk2_extract/zlib_validation_log.txt");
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
