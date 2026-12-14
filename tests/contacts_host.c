// Host test of your DMR contacts (src/contacts.c) on a RAM flash: add, sort, change, find, delete, the ID limit,
// a full list; and the sector the PC page writes (tools/flasher-template.html ctEncode) read back as the radio reads it.
// Build: gcc -O1 -Isrc -o build/contacts_host tests/contacts_host.c src/contacts.c && ./build/contacts_host [sector.bin]
#include <stdio.h>
#include <string.h>
#include "contacts.h"
#include "flash.h"
static unsigned char mem[4096];
uint8_t port_sect[4096];
int flash_read(uint32_t a, void *b, uint32_t n) { if (a < FLASH_CONTACTS || a + n > FLASH_CONTACTS + 4096) return 0; memcpy(b, mem + (a - FLASH_CONTACTS), n); return 1; }
int flash_save(uint32_t a, const void *b, uint32_t n) { if (a != FLASH_CONTACTS || n != 4096) return 0; memcpy(mem, b, n); return 1; }
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %s\n", what); } } while (0)
static contact_t mk(const char *n, uint32_t id, int p) { contact_t c; memset(&c, 0, sizeof c); strncpy(c.name, n, CT_NAME); c.id = id; c.priv = (uint8_t)p; return c; }
static const char *name_at(int i) { static contact_t c; return contacts_get(i, &c) ? c.name : "?"; }
int main(int argc, char **argv)
{
	memset(mem, 0xFF, sizeof mem);
	CHECK(contacts_count() == 0, "an erased sector: no contacts");
	contact_t c = mk("JOSE", 2431111, 1);
	CHECK(contacts_put(-1, &c) == 0, "the first one goes in at 0");
	c = mk("ANA", 214, 0); CHECK(contacts_put(-1, &c) == 0, "ANA sorts before JOSE");
	c = mk("bea", 2142, 0); CHECK(contacts_put(-1, &c) == 1, "lower-case bea sorts as BEA, between them");
	CHECK(contacts_count() == 3 && !strcmp(name_at(0), "ANA") && !strcmp(name_at(1), "bea") && !strcmp(name_at(2), "JOSE"), "the order ANA, bea, JOSE");
	contact_t f; CHECK(contacts_find(2431111, &f) == 2 && f.priv && !strcmp(f.name, "JOSE"), "find JOSE by his ID");
	CHECK(contacts_find(999, 0) == -1, "an unknown ID: not found");
	c = mk("ZOE", 2431111, 1); CHECK(contacts_put(2, &c) == 2, "JOSE renamed ZOE stays last");
	CHECK(contacts_find(2431111, &f) == 2 && !strcmp(f.name, "ZOE"), "find sees the new name (cache cleared)");
	c = mk("AAA", 1, 0); CHECK(contacts_put(2, &c) == 0, "ZOE renamed AAA moves first");
	CHECK(contacts_count() == 3, "a change adds nothing");
	c = mk("BIG", CT_ID_MAX, 1); CHECK(contacts_put(-1, &c) >= 0, "16777215 is taken");
	c = mk("TOOBIG", CT_ID_MAX + 1, 1); CHECK(contacts_put(-1, &c) == -1, "16777216 is refused");
	c = mk("ZERO", 0, 1); CHECK(contacts_put(-1, &c) == -1, "ID 0 is refused");
	CHECK(contacts_del(0) && contacts_count() == 3 && !strcmp(name_at(0), "ANA"), "delete the first");
	contacts_reload(); CHECK(contacts_count() == 3, "read again from the flash: still 3");
	for (int i = contacts_count(); i < CT_MAX; i++) { char n[13]; snprintf(n, sizeof n, "N%03d", i); c = mk(n, 3000000u + (uint32_t)i, 1); contacts_put(-1, &c); }
	CHECK(contacts_count() == CT_MAX, "255 fit");
	c = mk("ONEMORE", 3999999, 1); CHECK(contacts_put(-1, &c) == -1 && contacts_count() == CT_MAX, "the 256th is refused");
	c = mk("CHANGED", 3999999, 1); CHECK(contacts_put(5, &c) >= 0 && contacts_count() == CT_MAX, "a change in a full list still works");
	{	// the built-in talk groups: put in once, into a list that has some already; deleted ones stay deleted
		static const ct_default_t d[] = { { 91, "Worldwide" }, { 214, "Spain" }, { 9, "Local" } };
		memset(mem, 0xFF, sizeof mem); contacts_reload();
		c = mk("ANA", 214, 0); contacts_put(-1, &c);
		mem[8] = 0;			// as a list made before this (no flag)
		contacts_reload();
		CHECK(contacts_seed(d, 3) && contacts_count() == 3, "seeded: 91 and 9 added, 214 was there");
		CHECK(!strcmp(name_at(0), "ANA") && !strcmp(name_at(1), "Local") && !strcmp(name_at(2), "Worldwide"), "seeded in name order");
		CHECK(contacts_del(2) && contacts_count() == 2, "Worldwide deleted");
		CHECK(!contacts_seed(d, 3) && contacts_count() == 2, "not put back at the next start");
		memset(mem, 0xFF, sizeof mem); contacts_reload();
		CHECK(contacts_seed(d, 3) && contacts_count() == 3, "an erased sector gets all three");
	}
	if (argc > 1) {			// the PC page's sector: JOSE 2431111 private, ANA 214 group, sorted ANA first
		FILE *fp = fopen(argv[1], "rb"); CHECK(fp && fread(mem, 1, 4096, fp) == 4096, "the PC page's sector read"); if (fp) fclose(fp);
		contacts_reload();
		CHECK(contacts_count() == 2 && !strcmp(name_at(0), "ANA") && !strcmp(name_at(1), "JOSE"), "the PC page's contacts, in the radio's order");
		CHECK(contacts_find(2431111, &f) == 1 && f.priv, "JOSE private from the PC page");
		CHECK(contacts_find(214, &f) == 0 && !f.priv, "ANA a group from the PC page");
		c = mk("CARL", 2140001, 1); CHECK(contacts_put(-1, &c) == 1, "the radio adds to the PC page's list in order");
	}
	printf("contacts_host: %d checks, %d failed\n", checks, fails);
	return fails != 0;
}
