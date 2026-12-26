import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Proxy;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.cert.Certificate;
import javax.net.ssl.HttpsURLConnection;

// VoidNet - tiny HTTPS POST helper run via app_process by void_daemon.
// Stdin format (hides URL & TLS pins from /proc/<pid>/cmdline):
//   <https url>\n<comma-separated spki sha256 pins>\n<json body>
// Connects with Proxy.NO_PROXY and enforces SHA-256 SPKI certificate pinning.
public final class VoidNet {
    private static String hex(byte[] d) {
        char[] h = "0123456789abcdef".toCharArray();
        char[] o = new char[d.length * 2];
        for (int i = 0; i < d.length; i++) {
            int v = d[i] & 0xff;
            o[i * 2] = h[v >>> 4];
            o[i * 2 + 1] = h[v & 15];
        }
        return new String(o);
    }

    public static void main(String[] args) {
        try {
            ByteArrayOutputStream bo = new ByteArrayOutputStream();
            InputStream in = System.in;
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) > 0) {
                bo.write(buf, 0, n);
                if (bo.size() > 65536) return;
            }
            byte[] all = bo.toByteArray();
            int nl1 = -1, nl2 = -1;
            for (int i = 0; i < all.length; i++) {
                if (all[i] == '\n') {
                    if (nl1 < 0) nl1 = i;
                    else { nl2 = i; break; }
                }
            }
            if (nl1 < 0 || nl2 < 0) return;

            String url = new String(all, 0, nl1, StandardCharsets.UTF_8).trim();
            String pins = new String(all, nl1 + 1, nl2 - nl1 - 1, StandardCharsets.UTF_8).trim();
            int bodyOff = nl2 + 1;
            int bodyLen = all.length - bodyOff;
            if (!url.startsWith("https://") || bodyLen <= 0) return;

            HttpURLConnection raw = (HttpURLConnection) new URL(url).openConnection(Proxy.NO_PROXY);
            if (!(raw instanceof HttpsURLConnection)) return;
            HttpsURLConnection c = (HttpsURLConnection) raw;
            c.setConnectTimeout(8000);
            c.setReadTimeout(8000);
            c.setInstanceFollowRedirects(false);
            c.setDoOutput(true);
            c.setRequestMethod("POST");
            c.setRequestProperty("Content-Type", "application/json");
            c.setRequestProperty("Accept", "application/json");
            c.setRequestProperty("User-Agent", "void/1");
            c.connect();

            if (pins.length() > 0) {
                Certificate[] chain = c.getServerCertificates();
                MessageDigest md = MessageDigest.getInstance("SHA-256");
                boolean ok = false;
                for (Certificate cert : chain) {
                    byte[] der = cert.getPublicKey().getEncoded();
                    md.reset();
                    String h = hex(md.digest(der));
                    for (String p : pins.split(",")) {
                        if (p.length() > 0 && p.equalsIgnoreCase(h)) {
                            ok = true;
                            break;
                        }
                    }
                    if (ok) break;
                }
                if (!ok) {
                    c.disconnect();
                    System.exit(3);
                    return;
                }
            }

            OutputStream os = c.getOutputStream();
            os.write(all, bodyOff, bodyLen);
            os.flush();
            os.close();
            int code = c.getResponseCode();
            InputStream is = (code >= 400) ? c.getErrorStream() : c.getInputStream();
            if (is != null) {
                while ((n = is.read(buf)) > 0) System.out.write(buf, 0, n);
                is.close();
            }
            System.out.flush();
            c.disconnect();
        } catch (Throwable t) {
            System.exit(4);
        }
    }
}
