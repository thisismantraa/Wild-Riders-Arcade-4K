// Wild Hope: clean-room replacement for the few NAOMI BIOS services used by Wild Riders.
// Behaviour was deduced from the way the game calls them; no BIOS code or data is used.
#include "wh_bios.h"
#include "types.h"
#include "cfg/option.h"
#include "reios/reios.h"
#include "hw/sh4/sh4_core.h"
#include "hw/sh4/sh4_mem.h"
#include "hw/flashrom/nvmem.h"
#include "hw/naomi/naomi_flashrom.h"
#include <algorithm>

namespace wildhope::bios
{
bool installed;
constexpr u32 TABLE = 0x0c018000;
constexpr u32 STUBS_RAM = 0x0c018100;
constexpr u32 STUBS_ROM = 0x00050000;
constexpr u32 COIN_TABLE = 0x0c018200;
// Interrupt dispatchers found in the game code
constexpr u32 EXCEPTION_ENTRY = 0x0c1bc4e0;
constexpr u32 INTERRUPT_ENTRY = 0x0c1bc518;

static u32 rd(u32 a) { return ReadMem32_nommu(a); }
static void wr(u32 a, u32 v) { WriteMem32_nommu(a, v); }

// Coin settings: coins per credit, chute 1 & 2 multipliers, bonus adder. #27 (index 26) is free play.
static const u8 coinSettings[28][4] {
	{1,1,1,0},{1,1,1,0},{1,2,1,0},{1,2,2,0},{1,3,1,0},{1,3,3,0},{1,4,1,0},{1,4,4,0},{1,5,1,0},{1,5,5,0},
	{1,6,1,0},{1,6,6,0},{2,1,1,0},{1,1,1,2},{1,1,1,4},{1,1,1,5},{2,2,1,0},{3,1,1,0},{4,1,1,0},{5,1,1,0},
	{6,1,1,0},{2,3,1,0},{2,4,1,0},{3,2,1,0},{4,2,1,0},{4,3,1,0},{1,1,1,0},{1,1,1,0},
};
// Coin configuration (as laid out by the game)
enum { MAX_CREDITS = 0, CABINET = 4, CHUTE_TYPE = 8, FREE_PLAY = 12, COIN_SETTING = 16, SEQUENCES = 20,
	MULT1 = 52, MULT2 = 56, BONUS = 60, COIN_TO_CREDIT = 64 };
// Credit state
enum { REQUEST = 0, CREDITS = 16, BONUS_COINS = 32, PARTIAL = 48, QUEUE = 116, Q_WRITE = 180, Q_READ = 184 };

static bool freePlay(u32 cfg) { return rd(cfg + COIN_SETTING) == 26; }
static int chute(u32 cfg, int player) { return rd(cfg + CHUTE_TYPE) == 0 ? 0 : player; }

static u32 noop(Sh4Context&) { return 0; }

static u32 checkCoinConfig(Sh4Context& c)
{
	const u32 cfg = c.r[4];
	wr(cfg + FREE_PLAY, freePlay(cfg));
	if (rd(cfg + COIN_TO_CREDIT) == 0)
		wr(cfg + COIN_TO_CREDIT, 1);
	return 0;
}
static u32 coinSetting(Sh4Context& c) {
	return COIN_TABLE + std::min<u32>(c.r[4], 27) * 4;
}
static void status(u32 cfg, u32 st, u32 out)
{
	for (int p = 0; p < 4; p++)
	{
		const int ch = chute(cfg, p);
		const u32 credits = rd(st + CREDITS + ch * 4);
		const u32 need = rd(cfg + SEQUENCES + std::min<u32>(rd(st + REQUEST + p * 4), 7) * 4);
		WriteMem8_nommu(out + p * 4 + 0, credits);
		WriteMem8_nommu(out + p * 4 + 1, rd(st + PARTIAL + ch * 4));
		WriteMem8_nommu(out + p * 4 + 2, rd(cfg + COIN_TO_CREDIT));
		WriteMem8_nommu(out + p * 4 + 3, freePlay(cfg) || credits >= std::max(need, 1u) ? 2 : credits > 0 ? 1 : 0);
	}
}
static u32 initCredits(Sh4Context& c)
{
	const u32 st = c.r[5];
	for (u32 i = 0; i <= Q_READ; i += 4)
		wr(st + i, 0);
	status(c.r[4], st, c.r[7]);
	return 0;
}
static u32 checkBookkeeping(Sh4Context& c)
{
	// Never initialized: clear it and ask the game to save it
	if (rd(c.r[5]) != 0xffffffff)
		return 0;
	for (int i = 0; i < 56; i++)
		wr(c.r[5] + i * 4, 0);
	return 1;
}
static u32 updateStatus(Sh4Context& c) {
	status(c.r[4], c.r[5], c.r[6]);
	return 0;
}
static u32 processCoins(Sh4Context& c)
{
	const u32 cfg = c.r[4], st = c.r[5], out = c.r[6], service = c.r[7];
	const u32 coins = rd(c.r[15]);
	const u32 maxCredits = std::clamp<u32>(rd(cfg + MAX_CREDITS), 1, 99);
	const u32 perCredit = std::max<u32>(rd(cfg + COIN_TO_CREDIT), 1);
	const u32 bonus = rd(cfg + BONUS);
	u32 meter = 0;
	auto sound = [&]() {
		const u32 w = rd(st + Q_WRITE) & 15;
		wr(st + QUEUE + w * 4, 1);
		wr(st + Q_WRITE, (w + 1) & 15);
	};
	for (int i = 0; i < 4; i++)
	{
		const u32 creditAddr = st + CREDITS + chute(cfg, i) * 4;
		u32 credits = rd(creditAddr);
		const u32 before = credits;
		const u32 inserted = rd(coins + i * 4);
		if (inserted != 0)
		{
			meter += inserted;
			if (!freePlay(cfg))
			{
				const u32 partAddr = st + PARTIAL + chute(cfg, i) * 4;
				const u32 bonusAddr = st + BONUS_COINS + chute(cfg, i) * 4;
				u32 part = rd(partAddr) + inserted * std::max<u32>(rd(cfg + (i & 1 ? MULT2 : MULT1)), 1);
				if (bonus != 0)
				{
					u32 b = rd(bonusAddr) + inserted;
					part += b / bonus;
					wr(bonusAddr, b % bonus);
				}
				credits += part / perCredit;
				part %= perCredit;
				if (credits >= maxCredits)
					part = 0;
				wr(partAddr, part);
			}
			sound();
		}
		if ((service & (1 << i)) != 0 && !freePlay(cfg)) {
			credits++;
			sound();
		}
		credits = std::min(credits, maxCredits);
		if (credits != before)
			wr(creditAddr, credits);
	}
	status(cfg, st, out);
	return meter;
}
static u32 systemConfig(Sh4Context& c)
{
	const u32 s = c.r[4];
	wr(s + 0, std::clamp<int>(config::Region, 0, 2));	// Japan, USA, Export
	wr(s + 4, 1);	// attract mode sound
	wr(s + 8, 0);	// horizontal monitor
	wr(s + 12, 1);
	wr(s + 16, 0);
	return 0;
}
static u32 coinConfig(Sh4Context& c)
{
	const u32 cfg = c.r[4];
	wr(cfg + MAX_CREDITS, 24);
	wr(cfg + CABINET, read_naomi_eeprom(8) >> 4);
	wr(cfg + CHUTE_TYPE, read_naomi_eeprom(8) & 15);
	wr(cfg + COIN_SETTING, read_naomi_eeprom(9));
	wr(cfg + COIN_TO_CREDIT, std::max<u32>(read_naomi_eeprom(10), 1));
	wr(cfg + MULT1, std::max<u32>(read_naomi_eeprom(11), 1));
	wr(cfg + MULT2, std::max<u32>(read_naomi_eeprom(12), 1));
	wr(cfg + BONUS, read_naomi_eeprom(13));
	for (int i = 0; i < 8; i++) {
		const u8 v = read_naomi_eeprom(14 + i / 2);
		wr(cfg + SEQUENCES + i * 4, std::max<u32>(i & 1 ? v >> 4 : v & 15, 1));
	}
	return checkCoinConfig(c);
}

struct Service { u32 slot; bool rom; u32 (*fn)(Sh4Context&); };
static const Service services[] {
	{ 1, true, noop },
	{ 2, true, noop },			// regional variant check: standard machine
	{ 3, true, noop },
	{ 4, false, checkCoinConfig },
	{ 5, false, coinSetting },
	{ 6, false, initCredits },
	{ 7, false, checkBookkeeping },
	{ 8, false, updateStatus },
	{ 9, false, processCoins },
	{ 10, false, systemConfig },
	{ 11, false, coinConfig },
	{ 12, true, noop },
	{ 16, true, noop },
	{ 18, true, noop },
	{ 19, true, noop },
};

void install()
{
	installed = true;
	u8 *rom = nvmem::getBiosData();
	for (u32 i = 0; i < 0x200; i += 4)
		wr(TABLE + i, 0);
	for (u32 i = 0; i < std::size(services); i++)
	{
		const Service& s = services[i];
		if (s.rom) {
			*(u16 *)&rom[STUBS_ROM + i * 4] = REIOS_OPCODE;
			wr(TABLE + s.slot * 4, STUBS_ROM + i * 4);
		}
		else {
			WriteMem16_nommu(STUBS_RAM + i * 4, REIOS_OPCODE);
			wr(TABLE + s.slot * 4, STUBS_RAM + i * 4);
		}
	}
	// slot 17 (leave the game) stays 0: the machine restarts
	for (int i = 0; i < 28; i++)
		for (int j = 0; j < 4; j++)
			WriteMem8_nommu(COIN_TABLE + i * 4 + j, coinSettings[i][j]);
	// Exception vectors. The base differs from 0x0c000000 because the recompiler
	// can't tell the code at this address from the boot code at 0xa0000000.
	// The game embeds its own dispatchers: just route to them.
	constexpr u32 VBR = 0x0c008000;
	constexpr u16 RTE = 0x002b, NOP = 0x0009;
	WriteMem16_nommu(VBR + 0x00, RTE);
	WriteMem16_nommu(VBR + 0x02, NOP);
	WriteMem16_nommu(0x0c000010, RTE);	// address hardcoded in the game
	WriteMem16_nommu(0x0c000012, NOP);
	auto jump = [](u32 vector, u32 target) {
		// save r0 around a far jump, no other register is touched
		static const u16 code[] {
			0x2f06,	// mov.l r0,@-r15
			0xd001,	// mov.l @(1,pc),r0
			0x402b,	// jmp @r0
			0x60f6,	// mov.l @r15+,r0
		};
		for (int i = 0; i < 4; i++)
			WriteMem16_nommu(vector + i * 2, code[i]);
		wr(vector + 8, target);
	};
	jump(VBR + 0x100, EXCEPTION_ENTRY);
	jump(VBR + 0x400, EXCEPTION_ENTRY);
	jump(VBR + 0x600, INTERRUPT_ENTRY);
	// Handler table: 0x1c0 + event / 8
	for (u32 i = 0x1c0; i < 0x300; i += 4)
		wr(VBR + i, 0);
	wr(VBR + 0x19c, 0x0c00f000);

	// The game compares a scrambled text of its own with the end of the ROM to know it runs on a regular board
	const u8 *text = GetMemPtr(0x0c2f1b61, 112);
	for (int i = 0; i < 112; i++)
		rom[0x1ffd00 + i] = text[i] - (i & 7);
}

bool trap(Sh4Context& ctx, u32 pc)
{
	pc &= 0x1fffffff;
	for (u32 i = 0; i < std::size(services); i++)
		if (pc == (services[i].rom ? STUBS_ROM : STUBS_RAM) + i * 4)
		{
			ctx.r[0] = services[i].fn(ctx);
			return true;
		}
	return false;
}
}
