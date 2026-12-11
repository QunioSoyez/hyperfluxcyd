// HyperFlux CYD album-art converter.
//
// Last.fm serves album covers as progressive JPEGs, which the CYD's decoder (TJpg_Decoder)
// can't read. The board asks this Worker instead:
//   GET /?src=<Last.fm image URL>
// and gets the same cover back as a 300x300 baseline JPEG, converted by Cloudflare Images.
//
// Only Last.fm's image hosts are allowed, so this can't be used as an open proxy.

const ALLOWED_HOSTS = new Set(["lastfm.freetls.fastly.net", "lastfm-img.freetls.fastly.net"]);
const SIZE = 300;

function fail(status, message) {
  return new Response(message + "\n", { status, headers: { "Content-Type": "text/plain" } });
}

export default {
  async fetch(request) {
    if (request.method !== "GET") return fail(405, "GET only");

    const src = new URL(request.url).searchParams.get("src");
    if (!src) return fail(400, "missing src");

    let image;
    try {
      image = new URL(src);
    } catch {
      return fail(400, "bad src");
    }
    if (image.protocol !== "https:" || !ALLOWED_HOSTS.has(image.hostname) || !image.pathname.startsWith("/i/u/")) {
      return fail(400, "src must be a Last.fm image");
    }

    const resp = await fetch(image.toString(), {
      cf: { image: { format: "baseline-jpeg", width: SIZE, height: SIZE, fit: "cover", quality: 80 } },
    });
    if (!resp.ok) return fail(502, "upstream " + resp.status);

    // If Cloudflare couldn't convert it, it may pass the original through: refuse that,
    // so the board shows its no-art screen instead of failing to decode.
    const resized = resp.headers.get("cf-resized") || "";
    if (resized.includes("err")) return fail(502, "convert failed: " + resized);

    return new Response(resp.body, {
      headers: { "Content-Type": "image/jpeg", "Cache-Control": "public, max-age=86400" },
    });
  },
};
