// OCR Audio - activateLicense  (Base44 backend function, called by the plugins themselves)
// Body: { license_key, machine_id, machine_name, product }
// The first computer that activates a key owns it forever. Any other computer is refused.
// Returns a token signed with YOUR private key; plugins only accept tokens signed by that key.
//
// Secret needed (Dashboard -> Secrets):  OCRA_PRIVATE_KEY  = the private key from tools/OCR-License-Keys.html
import { createClientFromRequest } from "npm:@base44/sdk@0.8.54";
import { secrets } from "base44:runtime";

function b64url(bytes) {
  let s = "";
  for (const b of bytes) s += String.fromCharCode(b);
  return btoa(s).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

async function signToken(payload, privateKeyText) {
  const b64 = String(privateKeyText).replace(/-----[^-]+-----/g, "").replace(/\s+/g, "");
  const der = Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
  const key = await crypto.subtle.importKey("pkcs8", der, { name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" }, false, ["sign"]);
  const body = b64url(new TextEncoder().encode(JSON.stringify(payload)));
  const sig = new Uint8Array(await crypto.subtle.sign("RSASSA-PKCS1-v1_5", key, new TextEncoder().encode(body)));
  return body + "." + b64url(sig);
}

function fail(status, error, message) {
  return Response.json({ ok: false, error, message }, { status });
}

export default async function (req) {
  if (req.method !== "POST") return fail(405, "bad_request", "POST only");
  let body;
  try { body = await req.json(); } catch { return fail(400, "bad_request", "Bad request"); }

  const key = String(body.license_key ?? "").trim().toUpperCase();
  const machine = String(body.machine_id ?? "").trim().toLowerCase();
  const machineName = String(body.machine_name ?? "").trim().slice(0, 100);
  const product = String(body.product ?? "").trim().toLowerCase().slice(0, 40);
  if (!/^OCRA-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}$/.test(key)) return fail(400, "bad_key", "License keys look like OCRA-XXXX-XXXX-XXXX.");
  if (!/^[0-9a-f]{16,128}$/.test(machine)) return fail(400, "bad_machine", "Invalid computer ID.");

  const privateKey = secrets.get("OCRA_PRIVATE_KEY");
  if (!privateKey) return fail(500, "not_configured", "The OCR Audio license system isn't set up yet.");

  const base44 = createClientFromRequest(req);
  const db = base44.asServiceRole.entities.OcrLicense;
  const rows = await db.filter({ license_key: key });
  const license = rows[0];
  if (!license) return fail(404, "invalid_key", "That license key doesn't exist.");
  if (license.revoked) return fail(403, "revoked", "This license has been disabled. Contact OCR Audio support.");
  if (license.machine_id && license.machine_id !== machine)
    return fail(409, "already_used", "This license is already activated on another computer. Each license works on one computer only.");

  await db.update(license.id, {
    machine_id: machine,
    machine_name: machineName || license.machine_name || "",
    activated_at: license.activated_at || new Date().toISOString(),
    last_product: product,
    activations: (Number(license.activations) || 0) + 1,
  });

  // product "*" = valid for every OCR Audio plugin on this computer
  const token = await signToken({ v: 2, product: "*", key, machine, email: license.email, name: license.name || "",
                                  issued: Math.floor(Date.now() / 1000) }, privateKey);
  return Response.json({ ok: true, token, licensed_to: license.name || license.email });
}
