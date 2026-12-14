// The PC page's contact code (tools/flasher-template.html) on node: encode the way the page writes, for contacts_host.
// node tests/contacts_web.mjs out.bin
import fs from "fs";
const html = fs.readFileSync(new URL("../tools/flasher-template.html", import.meta.url), "utf8");
const a = html.indexOf("const CT_MAX = "), b = html.indexOf("function ctShow");
if (a < 0 || b < 0) throw new Error("the contact code is not in the page");
const u16 = (b, o) => b[o] | b[o + 1] << 8;
const code = html.slice(a, b) + "; return { ctEncode, ctDecode, ctSorted, ctAscii };";
const { ctEncode, ctDecode, ctAscii } = new Function("u16", "$", code)(u16, () => null);
let fails = 0, n = 0; const check = (c, w) => { n++; if (!c) { fails++; console.log("FAIL " + w); } };
const sec = ctEncode([{ name: "JOSE", id: 2431111, priv: true }, { name: "ANA", id: 214, priv: false }]);
const back = ctDecode(sec);
check(back.length === 2 && back[0].name === "ANA" && back[1].name === "JOSE", "decoded in the radio's order");
check(back[1].id === 2431111 && back[1].priv && !back[0].priv && back[0].id === 214, "IDs and call types kept");
check(ctAscii("José Ñ") === "Jose N", "names cut to plain ASCII");
let threw = false; try { ctEncode(Array.from({ length: 256 }, (_, i) => ({ name: "X", id: i + 1, priv: false }))); } catch (e) { threw = true; } check(threw, "256 refused");
fs.writeFileSync(process.argv[2] || "/tmp/ct_web.bin", sec);
console.log(`contacts_web: ${n} checks, ${fails} failed`); process.exit(fails ? 1 : 0);
