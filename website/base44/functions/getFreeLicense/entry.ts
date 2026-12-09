// OCR Audio - getFreeLicense  (Base44 backend function)
// Your FREE DOWNLOAD button calls this with { email, name }.
// It creates the person's lifetime OCR Audio license (OCRA-XXXX-XXXX-XXXX), saves it, emails it and returns it.
// One license per email, and it unlocks EVERY OCR Audio plugin. Asking again with the same email returns the same key.
import { createClientFromRequest } from "npm:@base44/sdk@0.8.54";

const ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // no 0/O or 1/I mix-ups
const DOWNLOAD_PAGE = "";                              // optional: link put in the email, e.g. "https://yoursite.com/downloads"

function makeKey() {
  const bytes = new Uint8Array(12);
  crypto.getRandomValues(bytes);
  const chars = Array.from(bytes, (b) => ALPHABET[b % 32]).join("");
  return "OCRA-" + chars.slice(0, 4) + "-" + chars.slice(4, 8) + "-" + chars.slice(8, 12);
}

// CORS, so the drag-and-drop HTML widget works inside a Base44 "Embed" block (or any other page)
const CORS = { "Access-Control-Allow-Origin": "*", "Access-Control-Allow-Methods": "POST, OPTIONS",
               "Access-Control-Allow-Headers": "Content-Type" };
const reply = (obj, status = 200) => Response.json(obj, { status, headers: CORS });

export default async function (req) {
  if (req.method === "OPTIONS") return new Response(null, { status: 204, headers: CORS });
  if (req.method !== "POST") return reply({ ok: false, message: "POST only" }, 405);
  let body;
  try { body = await req.json(); } catch { return reply({ ok: false, message: "Bad request" }, 400); }

  const email = String(body.email ?? "").trim().toLowerCase();
  const name = String(body.name ?? "").trim().slice(0, 100);
  if (!/^[^@\s]{1,64}@[^@\s]+\.[^@\s]{2,}$/.test(email))
    return reply({ ok: false, message: "Please enter a valid email address." }, 400);

  const base44 = createClientFromRequest(req);
  const db = base44.asServiceRole.entities.OcrLicense;

  const existing = await db.filter({ email });
  let license = existing.find((l) => !l.revoked);
  let isNew = false;
  if (!license) {
    let key = makeKey();
    for (let i = 0; i < 5 && (await db.filter({ license_key: key })).length > 0; i++) key = makeKey();
    license = await db.create({ license_key: key, email, name, machine_id: "", machine_name: "", activations: 0, revoked: false });
    isNew = true;
  }

  let emailed = false;
  try {
    await base44.asServiceRole.integrations.Core.SendEmail({
      to: email,
      subject: "Your OCR Audio license key",
      body:
        `Hi${name ? " " + name : ""},\n\n` +
        `Your lifetime OCR Audio license:\n\n    ${license.license_key}\n\n` +
        `It unlocks every OCR Audio plugin, forever, on one computer.\n` +
        `Open the plugin, click the license badge, paste the key and press Activate.\n\n` +
        (DOWNLOAD_PAGE ? `Downloads: ${DOWNLOAD_PAGE}\n\n` : "") +
        `Keep this email - it's your proof of license.\n\n- OCR Audio`,
    });
    emailed = true;
  } catch (_) { /* the key is still shown on the page */ }

  return reply({ ok: true, license_key: license.license_key, new: isNew, emailed });
}
