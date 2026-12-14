// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: your own DMR contacts in the data flash (see contacts.h for the layout)
#include <string.h>
#include "contacts.h"
#include "flash.h"

#define HDR 16u
#define REC 16u
extern uint8_t port_sect[4096];	// one sector, for the writes (shared with the cable link's buffer, as chans.c)
#define sec port_sect

static int n = -1;			// how many (-1: not looked at yet)
static struct { uint32_t id; int16_t at; } last[4];	// the last answers of contacts_find (a call asks many times a second)
static uint8_t last_next;
static void forget(void) { for (int i = 0; i < 4; i++) last[i].id = 0; }

static void open_list(void)
{
	uint8_t h[HDR];
	n = 0; forget();
	if (!flash_read(FLASH_CONTACTS, h, HDR) || memcmp(h, "WXCT", 4) || (h[6] | h[7] << 8) != REC) return;
	int k = h[4] | h[5] << 8;
	n = k <= CT_MAX ? k : 0;
}
void contacts_reload(void) { n = -1; }
int contacts_count(void) { if (n < 0) open_list(); return n; }

static void decode(const uint8_t *r, contact_t *c)
{
	c->id = r[0] | r[1] << 8 | (uint32_t)r[2] << 16;
	c->priv = r[3] & 1;
	int k = 0;
	for (; k < CT_NAME && r[4 + k] && r[4 + k] != 0xFF; k++) c->name[k] = (char)(r[4 + k] >= 32 && r[4 + k] < 127 ? r[4 + k] : '?');
	c->name[k] = 0;
}
int contacts_get(int i, contact_t *c)
{
	uint8_t r[REC];
	if (i < 0 || i >= contacts_count() || !flash_read(FLASH_CONTACTS + HDR + REC * (uint32_t)i, r, REC)) return 0;
	decode(r, c);
	return 1;
}
int contacts_find(uint32_t id, contact_t *c)
{
	if (!id) return -1;
	int cnt = contacts_count();
	if (!cnt) return -1;
	for (int j = 0; j < 4; j++) if (last[j].id == id) { if (last[j].at >= 0 && c) contacts_get(last[j].at, c); return last[j].at; }
	int j = last_next++ & 3, at = -1;
	for (int i = 0; i < cnt; i++) {
		uint8_t r[REC];
		if (!flash_read(FLASH_CONTACTS + HDR + REC * (uint32_t)i, r, REC)) break;
		if ((r[0] | r[1] << 8 | (uint32_t)r[2] << 16) == id) { at = i; if (c) decode(r, c); break; }
	}
	last[j].id = id; last[j].at = (int16_t)at;
	return at;
}

static int before(const contact_t *a, const uint8_t *r)	// a sorts before record r (by name, then ID)
{
	contact_t b; decode(r, &b);
	for (int k = 0; k <= CT_NAME; k++) {
		int x = (unsigned char)a->name[k], y = (unsigned char)b.name[k];
		if (x >= 'a' && x <= 'z') x -= 32;
		if (y >= 'a' && y <= 'z') y -= 32;
		if (x != y) return x < y;
		if (!x) break;
	}
	return a->id < b.id;
}
static int write_back(int cnt)
{
	memcpy(sec, "WXCT", 4);
	sec[4] = (uint8_t)cnt; sec[5] = (uint8_t)(cnt >> 8); sec[6] = REC; sec[7] = 0;
	memset(sec + 8, 0, 8); sec[8] = 1;	// (the built-in talk groups: handled, never put back)
	memset(sec + HDR + REC * (uint32_t)cnt, 0xFF, 4096 - HDR - REC * (uint32_t)cnt);
	forget();
	if (!flash_save(FLASH_CONTACTS, sec, 4096)) { n = -1; return 0; }
	n = cnt;
	return 1;
}
static int load_sector(void)
{
	int cnt = contacts_count();
	if (!flash_read(FLASH_CONTACTS, sec, 4096)) return -1;
	if (memcmp(sec, "WXCT", 4)) cnt = 0;	// a fresh (erased) sector
	return cnt;
}
int contacts_del(int i)
{
	int cnt = load_sector();
	if (cnt < 0 || i < 0 || i >= cnt) return 0;
	uint8_t *at = sec + HDR + REC * (uint32_t)i;
	memmove(at, at + REC, REC * (uint32_t)(cnt - i - 1));
	return write_back(cnt - 1);
}
static int insert(int cnt, const contact_t *c)	// into the sector in RAM at its sorted place (room checked before)
{
	int w = 0;
	while (w < cnt && !before(c, sec + HDR + REC * (uint32_t)w)) w++;
	uint8_t *at = sec + HDR + REC * (uint32_t)w;
	memmove(at + REC, at, REC * (uint32_t)(cnt - w));
	memset(at, 0, REC);
	at[0] = (uint8_t)c->id; at[1] = (uint8_t)(c->id >> 8); at[2] = (uint8_t)(c->id >> 16); at[3] = c->priv ? 1 : 0;
	for (int k = 0; k < CT_NAME && c->name[k]; k++) at[4 + k] = (uint8_t)c->name[k];
	return w;
}
int contacts_put(int i, const contact_t *c)
{
	if (!c->id || c->id > CT_ID_MAX) return -1;
	int cnt = load_sector();
	if (cnt < 0) return -1;
	if (i >= 0 && i < cnt) {			// changed: out of its old place first
		uint8_t *at = sec + HDR + REC * (uint32_t)i;
		memmove(at, at + REC, REC * (uint32_t)(cnt - i - 1));
		cnt--;
	} else if (cnt >= CT_MAX) return -1;
	int w = insert(cnt, c);
	return write_back(cnt + 1) ? w : -1;
}
int contacts_seed(const ct_default_t *d, int nd)
{
	uint8_t h[HDR];
	if (flash_read(FLASH_CONTACTS, h, HDR) && !memcmp(h, "WXCT", 4) && h[8] == 1) return 0;	// done before (or the PC wrote them)
	int cnt = load_sector();
	if (cnt < 0) return 0;
	for (int i = 0; i < nd && cnt < CT_MAX; i++) {
		int have = 0;
		for (int j = 0; j < cnt && !have; j++) { const uint8_t *r = sec + HDR + REC * (uint32_t)j; have = (r[0] | r[1] << 8 | (uint32_t)r[2] << 16) == d[i].id && !(r[3] & 1); }
		if (have) continue;
		contact_t c; memset(&c, 0, sizeof c); c.id = d[i].id;
		strncpy(c.name, d[i].name, CT_NAME);
		insert(cnt, &c); cnt++;
	}
	return write_back(cnt);
}
