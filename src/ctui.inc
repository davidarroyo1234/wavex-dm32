// SPDX-License-Identifier: GPL-3.0-or-later
// ---- WaveX DM-32: your own DMR contacts in the Contacts app (contacts.h), and talking to one on the channel in use.
// Included by ui.c after wx11.inc (the multi-tap letters), before the key handling.
// The list: "Settings" (your IDs and DMR privacy), "+ New contact", "Channel's TG" (when a contact is in use), "Last
// heard" (the last DMR caller), then your contacts by name (the built-in talk groups among them, put in once: delete
// the ones you don't want). OK talks to it: on a DMR channel (a repeater too) the channel is kept, frequency, color
// code and slot; only where PTT goes changes, until another channel is picked. # edits (or saves the last caller as a
// contact), * twice deletes.
enum { CK_SET, CK_NEW, CK_BACK, CK_LAST, CK_MINE };
static int ct_back, ct_del = -1;
static uint32_t ct_last;
static int ct_ed, ct_ed_i, ct_typing;	// the editor: on, which contact (-1 new), typing into the field
static contact_t ct_c;
static char ct_buf[16];
enum { CF_NAME, CF_ID, CF_TYPE, CF_N };

static uint32_t ct_last_caller(void) { for (int i = 0; i < recent_n; i++) if (recent[i].src) return recent[i].src; return 0; }
static int ct_rows(void)	// the Contacts list's length (and which of the extra rows it has)
{
	ct_back = radio_dst_active(); ct_last = ct_last_caller();
	return 2 + ct_back + (ct_last ? 1 : 0) + contacts_count();
}
static int ct_first(void) { return 2 + ct_back + (ct_last ? 1 : 0); }	// the row of the first contact
static int ct_kind(int i, int *k)	// what a row is (k: which contact)
{
	*k = 0;
	if (i == 0) return CK_SET;
	if (i == 1) return CK_NEW;
	i -= 2;
	if (ct_back) { if (!i) return CK_BACK; i--; }
	if (ct_last) { if (!i) return CK_LAST; i--; }
	*k = i; return CK_MINE;
}
static char *put_who(char *p, uint32_t id)	// a contact's name, else the callsign from the ID database, else the ID
{
	contact_t c; char call[8], name[16];
	if (contacts_find(id, &c) >= 0 && c.name[0]) return put_s(p, c.name);
	if (iddb_count() && iddb_find(id, call, name)) return put_s(p, call);
	return put_u(p, id, 1, ' ');
}
static void ct_row(int i, char *a, char *b)
{
	int k, kind = ct_kind(i, &k);
	contact_t c;
	switch (kind) {
	case CK_SET: put_s(a, "Settings"); put_s(b, ">"); break;
	case CK_BACK: put_s(a, "Channel's TG"); put_u(b, radio_chan_own_tg(), 1, ' '); break;
	case CK_LAST: put_s(a, "Last heard"); put_who(b, ct_last); break;
	case CK_NEW: put_s(a, "+ New contact"); break;
	case CK_MINE:
		if (!contacts_get(k, &c)) break;
		if (c.name[0]) put_s(a, c.name); else put_u(a, c.id, 1, ' ');
		put_u(put_s(b, c.priv ? "ID " : "TG "), c.id, 1, ' ');
		break;
	}
}
// top right of the title: the contact the cursor is on (the first is 1), of how many the radio can keep ("6/255");
// nothing on the other rows (Settings, + New contact, ...)
static void ct_pos_draw(void)
{
	char t[16], *p;
	int k, kind = ct_kind(lst_i, &k);
	t[0] = 0;
	if (kind == CK_MINE) { p = put_u(t, (uint32_t)(k + 1), 1, ' '); *p++ = '/'; put_u(p, CT_MAX, 1, ' '); }
	gfx_text_box(&f_tiny, SAFE_W - 56, 24, 56, 16, 50 - gfx_text_w(&f_tiny, t), 0, t, C_DIM, C_BG);	// (painted once: no blink)
}
static void ct_list(int sel) { int n = ct_rows(); list_set(n, sel < n ? sel : n - 1, contact_row); }

// talk to it: on a DMR channel or the DMR VFO the radio stays where it is; otherwise the DMR VFO, as before
static void ct_use(uint32_t id, int group, const char *name)
{
	char t[80], *p;
	if (radio_dmr_in_use()) radio_dst_set(id, group);	// a DMR channel or the DMR VFO: it stays (1.6 radio_chan_call)
	else {
		settings[SET_TG].v = TG_CUSTOM; memcpy(&saved.x[130], &id, 4);	// a talk group not in the short list: kept as Custom
		for (int t2 = 0; t2 < 12; t2++) if (group && tg_ids[t2] == id) settings[SET_TG].v = (uint8_t)t2;
		settings[SET_MODE].v = 1;
		saved.v[SET_TG] = settings[SET_TG].v; saved.v[SET_MODE] = 1; settings_dirty();
		int was = 0;
		if (!radio_is_vfo()) { was = vfo_clean(); radio_toggle_vfo(); }
		radio_set_dmr(1, settings[SET_CC].v, settings[SET_TS].v + 1, group ? id : 9);
		if (!group) radio_dst_set(id, 0);
		screen = S_HOME; home_draw(); vfo_clean_note(was);
		return;
	}
	p = put_s(t, group ? "Talk group " : "Private call to ");
	if (name && name[0]) put_s(p, name); else put_u(p, id, 1, ' ');
	screen = S_HOME; home_draw(); toast(t);
}

// ---- the editor: Name, DMR ID, Call (group / private). Up/Down field, digits type, OK changes, Back saves, * cancels
static void cted_row(int i, char *a, char *b)
{
	static const char *const lab[CF_N] = { "Name", "DMR ID / TG", "Call" };
	put_s(a, lab[i]);
	if (ct_typing && i == lst_i) { put_s(put_s(b, ct_buf), "_"); return; }
	if (i == CF_NAME) put_s(b, ct_c.name[0] ? ct_c.name : "-");
	else if (i == CF_ID) { if (ct_c.id) put_u(b, ct_c.id, 1, ' '); else put_s(b, "-"); }
	else put_s(b, ct_c.priv ? "Private (a person)" : "Group (a TG)");
}
static const char *cted_keys(void) { return ct_typing ? "OK: done   Back: delete" : "OK: change  Back: save  *: cancel"; }
static void cted_draw(void) { list_draw(ct_ed_i < 0 ? "New contact" : "Edit contact", cted_keys()); }
static void cted_hint(void)	// only the line of keys under the list (typing starts or ends: it said the other one)
{
	list_hint(cted_keys());
}
static void cted_open(int i, const contact_t *from)
{
	ct_ed = 1; ct_ed_i = i; ct_typing = 0; ct_del = -1;
	ct_c = *from;
	list_set(CF_N, CF_NAME, cted_row);
	cted_draw();
}
static void cted_commit(void)
{
	if (!ct_typing) return;
	ct_typing = 0;
	if (lst_i == CF_NAME) { memset(ct_c.name, 0, sizeof ct_c.name); strncpy(ct_c.name, ct_buf, CT_NAME); return; }
	if (lst_i == CF_ID && ct_buf[0]) {
		uint32_t v = 0; for (int i = 0; ct_buf[i]; i++) v = v * 10 + (uint32_t)(ct_buf[i] - '0');
		ct_c.id = v <= CT_ID_MAX ? v : 0;	// (typing stops at the limit)
		if (v >= 1000000) ct_c.priv = 1;	// a 7-digit number is a person's ID (talk groups are shorter)
	}
}
static void cted_leave(int save)
{
	cted_commit();
	int at = -1, noid = 0;
	ct_ed = 0;
	if (save) {
		char call[8], name[16];
		if (!ct_c.id) { noid = 1; save = 0; }
		else {
			if (!ct_c.name[0] && iddb_count() && iddb_find(ct_c.id, call, name)) {	// no name: the database's
				char *p = put_s(ct_c.name, name[0] ? name : call); (void)p; ct_c.name[CT_NAME] = 0;
			}
			at = contacts_put(ct_ed_i, &ct_c);
		}
	}
	ct_rows();
	ct_list(at >= 0 ? ct_first() + at : 1);	// on it, or on "+ New contact"
	contacts_draw();
	if (save) toast(at >= 0 ? "Saved" : contacts_count() >= CT_MAX ? "Not saved: list full" : "Not saved: flash busy");
	else toast(noid ? "No DMR ID: not saved" : "Not changed");
}
static void cted_key1(int k);
static void cted_key(int k)
{
	int was = ct_typing;
	cted_key1(k);
	if (ct_ed && was != ct_typing) cted_hint();
}
static void cted_key1(int k)
{
	int f = lst_i;
	if (k == K_BACK) { if (ct_typing) { int n = (int)strlen(ct_buf); if (n) ct_buf[n - 1] = 0; else ct_typing = 0; list_row(f); return; } cted_leave(1); return; }
	if (k == K_STAR && !ct_typing) { cted_leave(0); return; }
	if (k == K_UP || k == K_DOWN) { cted_commit(); list_key(k); list_row(CF_TYPE); return; }	// (list_key redraws the two rows)
	if (ct_typing && k == K_OK) { cted_commit(); list_row(f); list_row(CF_TYPE); return; }	// (7 digits turn Call to Private)
	if (k >= K_0 && k <= K_9) {
		if (f == CF_NAME) { if (!ct_typing) { ct_typing = 1; ct_buf[0] = 0; mt_tap = -1; } multitap(ct_buf, CT_NAME, k); list_row(f); return; }
		if (f == CF_ID) {
			if (!ct_typing) { ct_typing = 1; ct_buf[0] = 0; }
			// DMR carries 24-bit IDs: a digit that would go past 16777215 is refused (it was cut to that silently)
			uint32_t v = 0; for (int i = 0; ct_buf[i]; i++) v = v * 10 + (uint32_t)(ct_buf[i] - '0');
			if (v * 10 + (uint32_t)(k - K_0) > CT_ID_MAX) { toast("DMR IDs go up to 16777215"); return; }
			int n = (int)strlen(ct_buf); ct_buf[n] = (char)('0' + k - K_0); ct_buf[n + 1] = 0;
			list_row(f); return;
		}
	}
	if (k == K_OK || k == K_P1 || k == K_P2) {
		if (f == CF_TYPE) { ct_c.priv = !ct_c.priv; list_row(f); return; }
		if (k == K_OK) { ct_typing = 1; ct_buf[0] = 0; mt_tap = -1; list_row(f); }
	}
}

// the list's keys past your IDs; 1 when handled
static int ct_key(int k)
{
	int kk, kind = ct_kind(lst_i, &kk);
	contact_t c;
	memset(&c, 0, sizeof c);
	if (k != K_STAR) ct_del = -1;
	if (k == K_OK) {
		switch (kind) {
		case CK_SET: ct_set = 1; list_set(C_IDS, 0, contact_row); contacts_draw(); return 1;
		case CK_BACK: radio_dst_clear(); screen = S_HOME; home_draw(); toast("The channel's talk group again"); return 1;
		case CK_LAST: { char nm[24]; put_who(nm, ct_last); ct_use(ct_last, 0, nm); return 1; }
		case CK_NEW: cted_open(-1, &c); return 1;
		default: if (contacts_get(kk, &c)) ct_use(c.id, !c.priv, c.name); return 1;
		}
	}
	if (k == K_HASH) {
		if (kind == CK_MINE && contacts_get(kk, &c)) { cted_open(kk, &c); return 1; }
		if (kind == CK_LAST) { c.id = ct_last; c.priv = 1; cted_open(-1, &c); return 1; }
		if (kind == CK_BACK && radio_dst_active()) { c.id = rv.tg; c.priv = !radio_dst_group(); cted_open(-1, &c); return 1; }
		return 1;
	}
	if (k == K_P2 && (kind == CK_MINE || kind == CK_LAST)) {	// a text to them: their chat (chats.inc)
		if (kind == CK_LAST) { c.id = ct_last; c.priv = 1; } else if (!contacts_get(kk, &c)) return 1;
		chat_from_ct = 1; chats_with(c.id, !c.priv); return 1;
	}
	if (k == K_STAR && kind == CK_MINE) {
		if (ct_del != kk) { ct_del = kk; toast("* again: delete it"); return 1; }
		ct_del = -1;
		int ok = contacts_del(kk);
		ct_list(lst_i);
		contacts_draw(); toast(ok ? "Deleted" : "Not deleted: flash busy");
		return 1;
	}
	return 0;
}
