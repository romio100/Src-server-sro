import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class PK2ZlibValidate {

    public static void main(String[] args) throws Exception {
        if (args.length < 3) {
            System.out.println("Usage: PK2ZlibValidate <pk2file> <offsetHex> <maxDecompressBytes>");
            return;
        }
        String pk2Path = args[0];
        long offset = Long.decode(args[1]);
        int maxDecompress = Integer.parseInt(args[2]);

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            // Read a chunk starting at offset
            int readChunk = 200000;
            byte[] chunk = new byte[readChunk];
            raf.seek(offset);
            int totalRead = 0;
            int toRead;
            while (totalRead < readChunk) {
                toRead = raf.read(chunk, totalRead, Math.min(readChunk - totalRead, 65536));
                if (toRead < 0) break;
                totalRead += toRead;
            }
            System.out.println("Read " + totalRead + " bytes from offset 0x" + Long.toHexString(offset));

            // Try decompression at the offset
            if (totalRead >= 2 && chunk[0] == 0x78) {
                try {
                    ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                    try (InflaterInputStream iis = new InflaterInputStream(
                            new ByteArrayInputStream(chunk, 0, totalRead))) {
                        byte[] dbuf = new byte[65536];
                        int dread;
                        while ((dread = iis.read(dbuf)) > 0 && decompressed.size() < maxDecompress) {
                            decompressed.write(dbuf, 0, dread);
                        }
                    }
                    byte[] decData = decompressed.toByteArray();
                    System.out.println("DECOMPRESSION SUCCESS at 0x" + Long.toHexString(offset));
                    System.out.println("Compressed bytes consumed: " + ((InflaterInputStream)null != null ? "N/A" : "see below"));
                    System.out.println("Decompressed size: " + decData.length + " bytes");
                    System.out.println("First 64 bytes decompressed: " + bytesToHex(decData, 0, Math.min(64, decData.length)));
                    
                    // Try to identify file type
                    String sig = identifyFileType(decData);
                    System.out.println("File type: " + (sig.isEmpty() ? "unknown" : sig));
                    
                    // Write decompressed data
                    String outFile = "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/pk2_extract/decompressed_0x" + Long.toHexString(offset) + ".bin";
                    try (FileOutputStream fos = new FileOutputStream(outFile)) {
                        fos.write(decData);
                    }
                    System.out.println("Written to: " + outFile);
                    
                    // SHA256 of decompressed
                    java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-256");
                    byte[] hash = md.digest(decData);
                    StringBuilder sb = new StringBuilder();
                    for (byte b : hash) sb.append(String.format("%02x", b));
                    System.out.println("SHA256(decompressed): " + sb.toString());
                    
                } catch (Exception e) {
                    System.out.println("DECOMPRESSION FAILED at 0x" + Long.toHexString(offset) + ": " + e.getMessage());
                }
            } else {
                System.out.println("Not a zlib stream at offset 0x" + Long.toHexString(offset) + " (byte0=0x" + Integer.toHexString(chunk[0] & 0xFF) + ")");
            }
        }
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
        if (data.length >= 4 && new String(data, 0, 4).equals("<?xml")) return "XML";
        if (data.length >= 2 && new String(data, 0, 2).equals("<s")) return "possible XML/SML";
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
