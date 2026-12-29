#include "includes.h"

//Full screen, automatic rate: only every second frame is drawn, always even ones or always odd ones. What a game has in the others only was
//never seen: half the ticker of Mario Tennis, half the stars of WWF Superstars, half of both boxers in Boxing, one of the two shadows in Top
//Rank Tennis. fs_blink (fullscreen.s) calls this for a frame that is to be drawn: it finds the sprites that blink, and puts them into its list.
//But whole figures and texts or nothing: what is next to a sprite that blinks belongs to it, all of it is taken, or none.

#pragma GCC optimize ("O2", "no-ipa-ra")	//(it runs for every frame drawn while something blinks: 2000 comparisons of two entries at the most. ipa-ra: the compiler
										//thinks that a static function leaves r1 as it is, but Thumb code for the ARM7 returns with pop {r1}, bx r1)

//f: fullscreen.s BL_NEW, a bit for each entry of the list of the frame left out. The others from there on
#define BL_TILL	f[-2]
#define BL_EACH	f[-1]
#define BL_ONCE	(f + 2)				//missing once
#define BL_OK	(f + 4)				//it blinks
#define BL_NO	(f + 6)				//it has only moved
#define BL_NOT	f[8]
#define BL_ADD	(f + 9)
#define BIT(list, i)	((list)[(i) >> 5] >> ((i) & 31) & 1)
#define SET(list, i)	((list)[(i) >> 5] |= 1u << ((i) & 31))
#define SY(w)	((w) & 0xFF)
#define SX(w)	((w) >> 8 & 0xFF)

//Two entries at once: d is the one less the other, Y in the low byte, X in the next, the tile in the third
#define SAME15(d)	(!((((d) + 0x0F0F) | (0x0F0F - (d))) & 0x00FFE0E0))	//the same tile, 15 pixels from there
#define SAME31(d)	(!(((d) + 0x1F1F) & 0x00FFC0C0))	//31 (one way 32)
#define NEAR15(d)	(!((((d) + 0x0F0F) | (0x0F0F - (d))) & 0xE0E0))		//any tile
#define NEAR31(d)	(!(((d) + 0x1F1F) & 0xC0C0))
#define NEAR6(d)	(!((((d) + 0x0606) | (0x0606 - (d))) & 0xF0F0))
#define NEAR3(d)	(!(((d) + 0x0303) & 0xF8F8))		//3 (4)
#define TILE		0xFF0000
#define TIGHT		1				//room was made: entries whose tile is empty are free
#define FULL		2				//there was no room for a group
#define WORK		400			//align: so many entries are compared at the most, when it looks for where the lists go on

struct group						//in video RAM (words only): the stack has little room to spare here
{
	u32 key;						//what was chosen last was chosen with this
	u32 misses;						//so many times in a row the lists did not go together
	u32 mode, frame;				//from fs_blink: 4 sprites of 16 lines (LCDC bit 2), 8 CGB (their bank bit counts); the frame
	u32 gone[2];					//a bit for each entry of the frame left out that this one has not (until choose, if the lists go together)
	u32 tight;						//TIGHT, FULL
	int work;						//so many entries may still be compared (from fs_blink: FS_STAMP)
	u32 taken;						//sprites taken
};

//fullscreen.s, in video RAM: the first entry e of the list with no bit of e - w in the mask. What is behind it, or 0
extern const u32 *fs_blinkscan(const u32 *list, const u32 *end, u32 w, u32 mask) __attribute__((long_call));
extern const u32 FS_OAMC[];			//the list drawn last
extern u32 fs_turn;					//fullscreen.s FS_TURN. Bit 8: FOUR
#define FOUR		0x100			//other_two has looked at the first two
#define DIFFER		9				//3 bits, fs_blinklist, the last three times: the even frames have not as many sprites as the odd ones
#define TWO			2				//6 bits, fs_blinklist: so many sprites had the frame two before,
#define ONE			12				//and so many the last one
#define TURNED		18				//to bit 31: the frame of the last turn
#define SINCE(f)	((f) - (turn >> TURNED) & 0x3FFF)
extern u32 fs_told;					//fullscreen.s
extern u32 fs_beat;					//fullscreen.s. other_two: the tiles that only the frame two before had, a bit for each class of 32
extern u32 fs_beat2;				//(fs_blinklist has both for its own: a game has one list for a frame, or several)
extern const u32 fs_dirty[];		//DIRTY_TILE_BITS: a bit for two tiles written since the last frame drawn, VRAM bank 1 from fs_dirty[6] on
extern const u32 fs_kind;			//FS_PPREF: not 0: only even frames are drawn, or odd ones, for a good reason

static const u32 *look_for(struct group *g, const u32 *list, const u32 *end, u32 w, u32 mask)
{
	const u32 *p;
	if (g->work <= 0)
	{
		return 0;
	}
	p = fs_blinkscan(list, end, w, mask);
	g->work -= (p ? p : end) - list + 8;
	return p;
}

//Is it in this list, too (within 3 pixels)? tile: TILE, or 0: any will do
#define near3(list, w, tile)		look_for(g, list, (list) + 40, (w) - 0x0303, 0xF8F8 | (tile))
//15. One way 16: that may be the next one of a row (the clouds of Arle no Bouken, two halves in turn). NEAR15 tells, where it matters
#define near15(list, end, w, tile)	look_for(g, list, end, (w) - 0x0F0F, 0xE0E0 | (tile))

static inline __attribute__((always_inline)) bool on(u32 w)		//is it on the screen?
{
	return SY(w) - 1 < 159u && SX(w) - 1 < 167u;
}

//Parked in the upper left corner, at most 7 by 7 pixels of it on the screen? It does not blink (Konami GB Collection Vol. 3 has nine there, in every second
//frame, and was 1.5% slower for them)
#define PARKED(w)	(!((w) & 0xF8F8))

static inline __attribute__((always_inline)) bool inner(u32 w)	//and more than 6 pixels from where it is not?
{
	return SY(w) - 23 < 115u && SX(w) - 15 < 139u;
}

static bool together(u32 v, u32 w)		//one sprite, in two frames? With the same tile, or at most 6 pixels from there; or both off the screen
{
	const u32 d = v - w;
	return SAME15(d) || (on(v) ? on(w) && NEAR6(d) : !on(w));
}

//An entry may blink if it was a sprite in the frame before this one (v), and something else, or nothing, at the same place in the list of this one (w)
//and of the one before that (u). (Or the other way round: this frame has it, and the one before it had nothing.)
static inline __attribute__((always_inline)) bool differs(u32 v, u32 w, u32 u)
{
	const u32 d = w - u;
	if (NEAR6(d))
	{
		return on(v) || (on(w) && on(u));
	}
	if (on(w))
	{
		//(or this frame's has come over the edge of the screen since then: the ticker of Mario Tennis, one letter of the other half was missing for
		//every one of these)
		return !on(u) && on(v) && !inner(w);
	}
	//It is gone, if it was that one there as well. Bubble Bobble (J): no, another one, its list begins 8 places further on
	return on(v) && (!on(u) || (!NEAR6(v - u) && ((v ^ u) & TILE || !inner(u))));
}

static __attribute__((noinline)) bool look(const u32 *now, const u32 *before, const u32 *last, u32 *f)
{
	const u32 *const end = before + 40;
	u32 bit = 1, m = 0, any = 0;
	last -= 1;
	do
	{
		const u32 v = *before++, w = *now++, d = v - w;
		last++;
		if (d && !NEAR6(d) && differs(v, w, *last) && !PARKED(v))
		{
			m |= bit;
		}
		bit <<= 1;
		if (!bit)
		{
			*f++ = m;
			any = m;
			m = 0;
			bit = 1;
		}
	} while (before != end);
	*f = m;
	return (any | m) != 0;
}

static int bits(u32 w)
{
	w -= w >> 1 & 0x55555555;
	w = (w & 0x33333333) + (w >> 2 & 0x33333333);
	return ((w + (w >> 4)) & 0x0F0F0F0F) * 0x01010101 >> 24;
}

static const u32 *used(const u32 *list)		//the end of the list: behind it there is nothing on the screen
{
	const u32 *end = list + 40;
	while (end != list && SY(end[-1]) - 1 >= 159u)
	{
		end--;
	}
	return end;
}

//v is an entry of the frame before. Did the frame before that have it as well, and this one does not? Then it does not blink: it is gone, or has its next
//picture. (This one does: there are two of them, close to each other, in turn)
static inline __attribute__((always_inline)) bool there_too(const u32 *now, const u32 *last, u32 v, struct group *g)
{
	return near15(last, last + 40, v, TILE) && !near15(now, now + 40, v, TILE);
}

//Do the lists of the two frames go together, but for some entries that only one has, or each its own, and all behind them are further on by so
//many (a shadow in Top Ranking Tennis, the marker of Mario Tennis, two of the four in NBA Hoopz, in turn)? Then all is known at once: what has
//only moved, and what is gone. What is gone blinks if this frame has nothing new next to it (else that is its next picture). But if nothing at all is
//left, only the second time: all of Little Nicky stood on a black screen once more
static __attribute__((noinline)) bool align(const u32 *now, const u32 *before, const u32 *last, u32 *f)
{
	struct group *g = (struct group*)(f + 11);
	const u32 *const kend = used(now), *const bend = used(before);
	const u32 *b = before, *k = now;
	u32 own[13];							//what only this frame has (more never come to anything: news * 2 <= both, and both are 40 at the most)
	int news = 0, both = 0, tries = 2, runs = 8;	//how many that are, and how many both have, for sure
	int i, work = WORK;
	u32 tiles = 0, turns[2] = { 0, 0 };		//turns: this frame has another sprite there, the same one as two frames before
	g->gone[0] = g->gone[1] = 0;
	for (; b < bend && k < kend; b++, k++)
	{
		const u32 v = *b, w = *k, d = v - w;
		if (!d)
		{
			both++;
		}
		else if (SAME15(d))
		{
			both++;
			if (!NEAR6(d) && b - before == k - now && on(v))
			{
				const u32 u = w - last[k - now];
				if (SAME15(u) && NEAR6(u))
				{
					SET(g->gone, b - before);	//(this frame has the one of two frames before at this place: there are two of them, close to each other, in turn)
				}
			}
		}
		else if (!on(w))
		{
			if (on(v))
			{
				SET(g->gone, b - before);	//gone, and nothing instead
			}
		}
		else if (on(v) && NEAR6(d))
		{
			const u32 u = w - last[k - now];
			if (b - before == k - now && SAME15(u) && NEAR6(u))
			{
				SET(turns, b - before);
			}
		}
		else
		{
			//From where on do they go together again, two in a row? With s more of this frame's and t of the other's, as few as can be. (The other frame
			//may have many more: the ball in the introduction of Zelda - Oracle of Seasons, 18 around Link's 2)
			int s, t, n = 39, at = -1;
			const u32 *p;
			if (!runs--)
			{
				return false;				//(7 are the most that ever came to something: Mario Tennis)
			}
			for (p = tiles ? k : kend; p != k; )
			{
				tiles |= 1u << (*--p >> 17 & 31);
			}
			for (t = 0; t <= n && b + t < bend; t++)
			{
				const u32 u = b[t];
				const u32 *end;
				if (!(tiles >> (u >> 17 & 31) & 1))
				{
					continue;
				}
				end = k + (n - t) + 1;
				if (end > kend)
				{
					end = kend;
				}
				for (p = k; work > 0 && (p = near15(p, end, u, TILE)); )
				{
					work -= p - k + 6;
					if (on(p[-1]) && NEAR15(p[-1] - u) && (b + t == before + 39 || p == now + 40 || together(b[t + 1], *p)))
					{
						at = p - 1 - k;
						n = at + t;
						break;
					}
				}
				work -= end - k + 6;
				if (work <= 0)
				{
					break;
				}
			}
			if (at < 0)
			{
				if (work <= 0)
				{
					return false;
				}
				if (news == 13)
				{
					return false;
				}
				own[news++] = w;
				if (news * 2 > both + 4)
				{
					return false;			//(as good as never comes to anything: Choplifter II's title, two halves of 21 sprites each)
				}
				if (on(v))
				{
					if (!NEAR15(d))			//(else it is another picture of the same,
					{
						SET(g->gone, b - before);
						if (!--tries)
						{
							return false;
						}
					}
					else if (NEAR6(w - last[k - now]))
					{
						SET(turns, b - before);	//but not if this frame's was there two frames before: the planet in R-Type II)
					}
				}
			}
			else
			{
				for (s = at, t = n - s; s | t; )
				{
					const bool pair = s == t && NEAR15(*b - *k);	//(as many in both: other pictures of the same)
					if (t)
					{
						if (on(*b))
						{
							if (!pair)
							{
								SET(g->gone, b - before);
							}
							else if (NEAR6(*k - last[k - now]) && (*b ^ *k) & TILE && !NEAR6(*b - *k))
							{
								SET(turns, b - before);	//(as above)
							}
						}
						b++;
						t--;
					}
					if (s)
					{
						if (on(*k))
						{
							if (news == 13)
							{
								return false;
							}
							own[news++] = *k;
						}
						k++;
						s--;
					}
				}
				both++;
			}
		}
	}
	for (; k < kend; k++)
	{
		if (on(*k))
		{
			if (news == 13)
			{
				return false;
			}
			own[news++] = *k;
		}
	}
	for (; b < bend; b++)
	{
		if (on(*b))
		{
			SET(g->gone, b - before);
		}
	}
	if (news * 2 > both)
	{
		return false;						//(some just happen to fit: the few that fly about in Altered Space)
	}
	for (i = 0; i < 40; i += 32)
	{
		const u32 gone = g->gone[i >> 5], ok = BL_OK[i >> 5];
		u32 m = gone, bit = 1, yes = 0, no = 0, here = 0;
		bool alone = false;
		for (b = before + i, k = last + i; m; m >>= 1, bit <<= 1, b++, k++)
		{
			u32 v;
			int j;
			if (!(m & 1))
			{
				alone = false;
				continue;
			}
			//Was it there two frames before as well? Then it is gone. (If the one before it in the list was not, it was not, either. Nor if this
			//frame has one there: two shadows close to each other, Top Ranking Tennis)
			v = *b;
			if (PARKED(v) || (together(v, *k) ? (SAME15(v - *k) && NEAR6(v - *k)) || !differs(v, now[b - before], *k) : !alone && (there_too(now, last, v, g) || g->work <= 0)))
			{
				alone = false;
				continue;
			}
			alone = true;
			yes |= bit;
			for (j = 0; j < news; j++)
			{
				const u32 w = own[j], d = w - v;
				if (!NEAR31(d))
				{
					continue;
				}
				if (SAME31(d))
				{
					if (NEAR3(d))
					{
						here |= bit;
					}
					else if (near3(last, w, TILE))
					{
						continue;			//(it was there two frames before? Then it blinks as well)
					}
					no |= bit;
					break;
				}
				if (NEAR6(d) && !(ok & bit))
				{
					if (NEAR3(d))
					{
						here |= bit;
					}
					no |= bit;
					break;
				}
			}
		}
		//Two sprites in turn at one place, next to one that blinks: part of the same figure (the ball in the introduction of Zelda - Oracle of Ages)
		yes &= ~no;
		m = turns[i >> 5];
		while ((bit = m & ~yes & (yes >> 1 | yes << 1)))
		{
			yes |= bit;
		}
		g->gone[i >> 5] = (gone | (m & yes)) & ~here;
		BL_NO[i >> 5] = no;
		f[i >> 5] = yes & ~no;
		BL_OK[i >> 5] = (both ? yes : yes & BL_ONCE[i >> 5]) & ~no;
		BL_ONCE[i >> 5] = yes & ~no;
	}
	return true;
}

//What is new of that is not in turn with something else if it is somewhere else in every frame, and only its place in the list is the same: this frame and
//the one two before each have a sprite there, not far off, that the other one has nowhere. Chee-Chai Alien: a spot goes around the ring in 8 frames, there
//were two of it
static __attribute__((noinline)) void jumping(const u32 *now, const u32 *before, const u32 *last, u32 *f)
{
	struct group *g = (struct group*)(f + 11);
	int i;
	for (i = 0; i < 40; i++)
	{
		if (BIT(f, i) && !BIT(BL_ADD, i))
		{
			const u32 v = before[i], w = now[i], u = last[i];
			if (on(w) && on(u) && NEAR31(v - w) && NEAR31(v - u) && !together(w, u) && !near15(last, last + 40, w, TILE) && !near15(now, now + 40, u, TILE))
			{
				const u32 others = ~(1u << (i & 31));
				f[i >> 5] &= others;
				BL_OK[i >> 5] &= others;
				BL_ONCE[i >> 5] &= others;
			}
		}
	}
}

//If not: v is an entry of the frame before. Has it only moved (Donkey Kong Country fills the OAM from both ends in turn)? This frame has it within
//15 pixels, or another tile within 6. But not if that is another sprite: that was there in the frame before, too (Bubble Bobble's bubbles were gone
//for a second when something came near, and all new ones were: the player is next to them); or two frames before, with the same tile (their other
//half, in turn). blinks: it does already
static __attribute__((noinline)) int moved(const u32 *now, const u32 *before, const u32 *last, u32 v, bool blinks, struct group *g)
{
	const u32 *p = now;
	while ((p = near15(p, now + 40, v, 0)))
	{
		const u32 w = p[-1], d = w - v;
		if (SY(w) - 1 >= 159u || !NEAR15(d))
		{
			continue;
		}
		if (SAME15(d))
		{
			const u32 *u = before;
			if (NEAR3(d) || !near3(last, w, TILE))
			{
				return 1;
			}
			while ((u = near15(u, before + 40, v, TILE)))
			{
				if ((u[-1] ^ v) & 0xFFFF && NEAR15(u[-1] - v))	//(there are more of them, next to each other: a row that moves)
				{
					return 1;
				}
			}
		}
		else if (!blinks && NEAR6(d) && !near3(before, w, TILE))
		{
			return 1;
		}
	}
	return 0;
}

//The lists do not go together: every entry is looked up on its own, as far as the time allows
static __attribute__((noinline)) void search(const u32 *now, const u32 *before, const u32 *last, u32 *f)
{
	struct group *g = (struct group*)(f + 11);
	const u32 turn = BL_EACH >> 26;
	u32 again[2], gone = 0;					//the last one that was missing
	const u32 *at = 0;
	bool shown = false, sure = false;		//and whether the last frame drawn had it from here
	int i;
	for (i = 0; i < 2; i++)
	{
		BL_ONCE[i] &= f[i];
		BL_OK[i] &= f[i];
		BL_NO[i] &= turn & 15 ? f[i] : 0;	//(those that moved: again every 16th time)
		again[i] = BL_OK[i] & 0x11111111 << (turn & 3);
	}
	for (i = 0; i < 128; i += 32)			//first what is not known yet, then one in four of those that blink, in turn
	{
		u32 *const h = f + (i >> 5 & 1);	//(for these 32: BL_ONCE and so on are h + 2 ...)
		const u32 *b = before + (i & 32);
		u32 m = i < 64 ? h[0] & ~(h[4] | h[6]) : again[i >> 5 & 1], bit = 1;
		for (; m; m >>= 1, bit <<= 1, b++)
		{
			const u32 v = *b;
			int r;
			if (!(m & 1) || !on(v))
			{
				continue;
			}
			//(Next to one that is missing, in the list and on the screen: the same figure. If this frame does not have the tile, it does not have its next
			//picture, either: 21 sprites of Choplifter II's title have to be found in one frame)
			if (at && b - at > 4u)
			{
				at = 0;
			}
			if (at && !NEAR31(v - gone))
			{
				at = 0;
			}
			r = at && !near15(now, now + 40, v, TILE) ? 0 : moved(now, before, last, v, (h[4] & bit) != 0, g);
			if (g->work < 500)				//(the rest is for choose)
			{
				return;
			}
			if (r)
			{
				h[2] &= ~bit;
				h[4] &= ~bit;
				h[6] |= bit;
				continue;
			}
			if (!at && !sure)
			{
				if (there_too(now, last, v, g))	//(the hero in Atlantis - The Lost Empire, whose list begins with him in every second frame, had two
				{								//heads for a moment every few steps)
					h[2] &= ~bit;
					h[4] &= ~bit;
					continue;
				}
				sure = true;					//(something blinks: Choplifter II's title leaves no time to ask for each row)
			}
			//Missing. For the first time: did the last frame drawn have it, or its picture before that (Mega Man Xtreme), but only from here? Not as
			//an entry of its own, or all that is gone from the screen would stay for one frame more
			if (!(h[2] & bit))
			{
				h[2] |= bit;
				if (!at)
				{
					const u32 *u = FS_OAMC;
					while ((u = near15(u, FS_OAMC + 40, v, 0)) && (u[-1] == last[u - 1 - FS_OAMC] || !on(u[-1])));
					shown = u != 0;
				}
				at = b;
				gone = v;
				if (!shown)
				{
					continue;
				}
			}
			h[4] |= bit;
		}
	}
}

//fs_blinkkeep: now = the OAM of a frame that is not drawn, old = the one of two frames before. The bits are of places in the list: if there is another
//sprite now (another tile, more than 6 pixels away), it is looked at again at once: the lower half of the figure in the title of Oira Jajamaru! Sekai
//Daibouken had moved up to the places of something else in the list, and was missing for half a second
void fs_blinkold(const u32 *now, const u32 *old, u32 *f)
{
	int i;
	for (i = 0; i < 40; i += 32)
	{
		const u32 *n = now + i, *o = old + i;
		u32 m = BL_NO[i >> 5] | BL_OK[i >> 5], bit = 1, other = 0;
		for (; m; m >>= 1, bit <<= 1, n++, o++)
		{
			if (m & 1)
			{
				const u32 v = *n, w = *o;
				if ((v ^ w) & TILE && !NEAR6(v - w))
				{
					other |= bit;
				}
			}
		}
		if (other)
		{
			BL_NO[i >> 5] &= ~other;
			BL_OK[i >> 5] &= ~other;
			BL_ONCE[i >> 5] &= ~other;
		}
	}
}

static bool shows(u32 w, u32 mode, int least)	//at least so many pixels
{
	const u32 *t = (const u32*)(XGB_VRAM + ((w >> 24 & mode & 8) << 10) + ((w >> 16 & (mode & 4 ? 0xFE : 0xFF)) << 4));
	int i = mode & 4 ? 8 : 4;
	do
	{
		u32 v = *t++;
		for (v = (v | v >> 8) & 0x00FF00FF; v; v &= v - 1)
		{
			if (--least <= 0)
			{
				return true;
			}
		}
	} while (--i);
	return false;
}

//to: words to use. Those that may be missing, their Y and X as in the list, and
#define BLINKS	0x1000000
#define GROUP	0x2000000	//of the group looked at
#define NUMBER(e)	((e) >> 16 & 63)

static __attribute__((noinline)) void choose(u32 *to, const u32 *now, const u32 *before, u32 *f, bool aligned)
{
	struct group *g = (struct group*)(f + 11);
	const u32 mode = g->mode;
	int m = 0, i, left = 0, hidden, taken = 0;
	bool counted = false;	//the entries whose tile is empty, too: only if there is no room without them, for that takes long
	u32 full = 0;
	u32 add[2] = { 0, 0 };
	g->taken = g->tight = 0;
	//What may be missing: what blinks, and what is not at its place
	if (aligned)
	{
		for (i = 0; i < 40; i += 32)
		{
			u32 gone = g->gone[i >> 5];
			const u32 *b = before + i;
			for (; gone; gone >>= 1, b++)
			{
				if (gone & 1 && on(*b) && !PARKED(*b))
				{
					const int n = b - before;
					to[m++] = (*b & 0xFFFF) | n << 16 | (BIT(BL_OK, n) ? BLINKS : 0);
				}
			}
		}
	}
	else
	{
		int open = 0, no, more;
		for (i = 0; i < 40; i++)
		{
			const u32 w = before[i], d = w - now[i];
			if (!d || !on(w) || PARKED(w))
			{
				continue;
			}
			if (BIT(BL_OK, i))
			{
				to[m++] = (w & 0xFFFF) | i << 16 | BLINKS;
				continue;
			}
			open += BIT(f, i) && !BIT(BL_ONCE, i) && !BIT(BL_NO, i);
			if (!NEAR3(d))
			{
				to[m++] = (w & 0xFFFF) | i << 16;
			}
		}
		//Not if four times as many have only moved: they fly about, and some just happen to be far from the others twice (Altered Space's letters: two
		//halves of 38 sprites each). Nor for two seconds after that. But those that are where they were, only at another place in the list, perhaps
		//with their next picture, do not count
		no = bits(BL_NO[0]) + bits(BL_NO[1]);
		more = no - 4 * (bits(BL_OK[0]) + bits(BL_OK[1]));
		for (i = 0; i < 40 && more > 0 && more <= no; i++)
		{
			if (BIT(BL_NO, i))
			{
				no--;						//(so many are left: until it is clear)
				if (NEAR3(before[i] - now[39 - i]) || near3(now, before[i], 0))
				{
					more--;
				}
			}
		}
		if (more > 0)
		{
			if (more > 4 * open)			//(else some that were not looked up yet may still change that)
			{
				BL_NOT = g->frame + 128;
				BL_TILL = g->frame;
				BL_EACH = 31;
			}
			goto done;
		}
	}
	for (i = 39; i >= 0 && left < m; i--)	//room for all of them?
	{
		left += !on(now[i]);
	}
	hidden = left;
	for (;;)
	{
		u32 y0, y1, x0, x1, w;
		int blink = 1, other = 0, was, n;
		bool grown;
		for (i = 0; i < m && !(to[i] & BLINKS); i++);
		if (i >= m)
		{
			break;
		}
		w = to[i];
		to[i] = w | GROUP;
		was = BIT(BL_ADD, NUMBER(w));
		y0 = y1 = SY(w);
		x0 = x1 = SX(w);
		do
		{
			grown = false;
			for (i = 0; i < m; i++)
			{
				u32 y, x;
				w = to[i];
				if (w & GROUP)
				{
					continue;
				}
				//24 up or down, 16 to the side: with a gap of 8 (texts) and sprites of 16 lines
				y = SY(w);
				if (y + 24 < y0 || y > y1 + 24)
				{
					continue;
				}
				x = SX(w);
				if (x + 16 < x0 || x > x1 + 16)
				{
					continue;
				}
				if (w & BLINKS)
				{
					blink++;
				}
				else if (!aligned && near3(now, w, 0))
				{
					to[i] = 0xFF;		//(nowhere. It is there, perhaps with its next picture: the enemies next to half a bubble in Bubble Bobble (U))
					continue;
				}
				else
				{
					other++;
				}
				to[i] = w | GROUP;
				was += BIT(BL_ADD, NUMBER(w));
				grown = true;
				if (y < y0) y0 = y;
				if (y > y1) y1 = y;
				if (x < x0) x0 = x;
				if (x > x1) x1 = x;
			}
		} while (grown);
		if (blink + other > left && !counted)
		{
			for (i = 0; i < 40; i++)
			{
				left += on(now[i]) && !shows(now[i], mode, 1);
			}
			counted = true;
		}
		//three quarters blink (of a group that was there last time, half), and there is room, if need be without those that
		//show next to nothing (the title of Choplifter II has 42 sprites, of the empty tile one, of a tile with 1 pixel two)
		for (i = 0; i < m && blink + other > left; i++)
		{
			w = to[i];
			if (w & GROUP && !shows(before[NUMBER(w)], mode, 3))
			{
				to[i] = 0xFF;
				if (w & BLINKS) blink--;
				else other--;
			}
		}
		n = blink + other;
		if (n <= left && blink >= (2 * was >= n ? other : 3 * other))
		{
			left -= n;
			taken += n;
			was = 1;
		}
		else
		{
			if (blink >= 3 * other)
			{
				full = FULL;
			}
			was = 0;
		}
		for (i = n = 0; i < m; i++)
		{
			w = to[i];
			if (!(w & GROUP))
			{
				to[n++] = w;
			}
			else if (was)
			{
				SET(add, NUMBER(w));
			}
		}
		m = n;
	}
	g->taken = taken;
	g->tight = full | (taken > hidden);
done:
	BL_ADD[0] = add[0];
	BL_ADD[1] = add[1];
}

//what the choice depends on: what blinks and what does not, and which of those that blink and are not taken are on the screen (the ticker of
//Mario Tennis has its next letter behind the edge). Every 16 frames it is made again
static u32 key(const u32 *before, const u32 *f, u32 frame)
{
	u32 w = f[4] * 7 + f[5] * 11 + f[6] * 13 + f[7] * 17 + (frame >> 4), left;
	int i;
	for (i = 0; i < 40; i += 32)
	{
		const u32 *b = before + i;
		for (left = BL_OK[i >> 5] & ~BL_ADD[i >> 5]; left; left >>= 1, b++)
		{
			if (left & 1 && on(*b))
			{
				w = w * 3 + left;
			}
		}
	}
	return w;
}

//Three frames, a, b and c have so many sprites. Is the last one more like the first than like the one between?
static bool like(int a, int b, int c)
{
	int near = c - a, far = c - b, apart = b - a;
	if (near < 0)
	{
		near = -near;
	}
	if (far < 0)
	{
		far = -far;
	}
	if (apart < 0)
	{
		apart = -apart;
	}
	return near < far && near < apart;
}

//Is there another sprite in the list within 6 pixels of w, that was not there in the frame w is of (last)?
static bool there(struct group *g, const u32 *list, const u32 *last, u32 w)
{
	const u32 *p = list;
	while ((p = look_for(g, p, list + 40, w - 0x0808, 0xF0F0)))
	{
		if (NEAR6(p[-1] - w) && !near15(last, last + 40, p[-1], TILE))
		{
			return true;
		}
	}
	return false;
}

static __attribute__((noinline)) u32 tiles(const u32 *list, int *number)	//and which tiles they have
{
	const u32 *const end = list + 40;
	u32 all = 0;
	int n = 0;
	do
	{
		const u32 w = *list;
		if (on(w))
		{
			n++;
			all |= 1u << (w >> 17 & 31);
		}
	} while (++list != end);
	*number = n;
	return all;
}

//Every 4th frame is drawn (the game is slower than real time)? What is there for two frames and not for the next two then always is, or never: the
//enemies in Battletoads & Double Dragon, SWIV, Return of the Ninja. Two frames that are drawn one after the other are looked at (2 to 5 of 16, as in
//fs_oamcheck, and the next one), and for each the one two before: if the third of these four has about as many sprites as the first and the fourth as the
//second, the frames drawn are the other two from now on: 6 further on, once. Or if a tile was there only in the frame two before, not in this one nor in
//the last one drawn, and that twice: SWIV has as many sprites in the others. Nor may another one be there instead, that would be its next picture: the
//rider in Supreme Snowboarding
static __attribute__((noinline)) void other_two(const u32 *now, const u32 *last, u32 frame, u32 *f)
{
	const u32 turn = fs_turn, was = fs_beat;
	const int two = turn >> TWO & 63, one = turn >> ONE & 63;
	int a, b, c;
	u32 only = tiles(last, &a);
	only &= ~tiles(now, &b);
	if (only)
	{
		only &= ~tiles(FS_OAMC, &c);
	}
	if (only)
	{
		struct group *g = (struct group*)(f + 11);
		const u32 *v = last;
		u32 gone = 0;
		g->work = 900;						//(fs_blinkfind sets it after this)
		do
		{
			const u32 w = *v, bit = 1u << (w >> 17 & 31);
			if (on(w) && only & bit && !there(g, now, last, w) && !there(g, FS_OAMC, last, w) && g->work > 0)
			{
				gone |= bit;
			}
		} while (++v != last + 40);
		only = gone;
	}
	fs_beat = only;
	if (SINCE(frame) >= 14 && (only & was || (turn & FOUR && frame - 2 & 4 && like(two, one, a) && like(one, a, b))))
	{
		fs_turn = frame << TURNED | 2;
		fs_beat = 0;
		BL_EACH = (BL_EACH & 0xFC000000) | 15;
	}
	else if (frame - 2 & 4)
	{
		fs_turn = turn & ~FOUR;
	}
	else
	{
		fs_turn = (turn & ~(63 << TWO | 63 << ONE | FOUR)) | a << TWO | b << ONE | (a != b ? FOUR : 0);
		if ((a != b || only) && BL_TILL - frame - 4 > 60)
		{
			BL_TILL = frame + 4;			//(the next one is looked at, too)
		}
	}
}

//The other half of the frames is drawn from now on, if that was not so for less than n frames. One comes later once
static void other_half(u32 frame, u32 n)
{
	const u32 turn = fs_turn;
	if (!fs_kind && SINCE(frame) >= n)
	{
		fs_turn = (turn & 0x3FFFC) | frame << TURNED | 1;
	}
}

//fs_blinkkeep: which of the sprite tiles are written already at line 0 of the frame left out? A bit for 16, the upper ones for VRAM bank 1
void fs_blinkwritten()
{
	const u32 *d = fs_dirty;
	u32 told = 0, bit = 1;
	int i;
	for (i = 0; i < 8; i++, d++)
	{
		u32 w;
		if (i == 4)
		{
			d += 2;
		}
		w = *d;
		if (!w)
		{
			bit <<= 4;
			continue;
		}
		if (w & 0xFF) told |= bit;
		if (w & 0xFF00) told |= bit << 1;
		if (w & 0xFF0000) told |= bit << 2;
		if (w >> 24) told |= bit << 3;
		bit <<= 4;
	}
	fs_told = told;
}

//Has the game written tiles of what was added last, or is now, since line 0 of the frame before (b: its list)?
static bool renewed(const u32 *b, const u32 *f)
{
	const struct group *g = (const struct group*)(f + 11);
	const u32 *const d = fs_dirty;
	int i;
	if (!(d[0] | d[1] | d[2] | d[3] | d[6] | d[7] | d[8] | d[9]))
	{
		return false;
	}
	for (i = 0; i < 40; i++, b++)
	{
		if (BIT(BL_ADD, i))
		{
			const u32 v = *b;
			u32 n = v >> 17 & 127, t = n >> 3;
			if (v >> 24 & g->mode & 8)
			{
				n += 192;
				t += 16;
			}
			if (d[n >> 5] >> (n & 31) & 1 && !(fs_told >> t & 1))
			{
				return true;
			}
		}
	}
	return false;
}

//fs_line0: this frame is to be drawn. If what is added to it has new tiles, the next one is instead, that has it itself: Daffy Duck was in pieces for one
//picture whenever his next one was loaded, at his old places with the new tiles
bool fs_blinkrenewed(u32 frame, const u32 *f)
{
	const u32 odd = frame - 1 & 1;			//(the frame before, that is)
	const u32 turn = fs_turn;
	if (fs_kind || SINCE(frame) < 16 || f[-4 + odd] != frame - 1 || !renewed(f - 44 + odd * (0x3800 / 4), f))
	{
		return false;
	}
	fs_turn = (turn & 0x3FFFC) | frame << TURNED;
	return true;
}

//ob_dma, a frame with several lists, for some lines each (this is the first one), drawn or not: the first four of 16 frames. fs_blinkfind has only one
//for a frame. Moorhuhn 3 has more sprites than fit, others in every second frame: a chicken was not there for as long as only even frames were drawn, or
//odd ones. The two halves differ if the third frame has about as many as the first and the fourth as the second, or if a tile is there in the first and
//the third only, or in the others
void fs_blinklist(const u32 *list, u32 frame)
{
	const u32 turn = fs_turn;
	const int two = turn >> TWO & 63, one = turn >> ONE & 63;
	int n = one;
	bool differ = false;
	if (frame & 16 && turn & 7 << DIFFER)
	{
		return;								//(they do: every second time will do)
	}
	frame &= 3;
	if (frame < 2 || one != two || fs_beat | fs_beat2)
	{
		u32 has = tiles(list, &n);
		differ = like(two, one, n);
		if (frame & 1)
		{
			has = ~has;
		}
		fs_beat = frame ? fs_beat & has : has;
		fs_beat2 = frame ? fs_beat2 & ~has : ~has;
	}
	fs_turn = (turn & ~(63 << TWO | 63 << ONE | (frame == 3 ? 7 << DIFFER : 0))) | (frame == 1 || differ ? one : n) << TWO | n << ONE
		| (frame == 3 ? (turn & 3 << DIFFER) << 1 | (differ || fs_beat | fs_beat2) << DIFFER : 0);
}

//fs_blinksnap: such a frame is drawn (one or two of the frames 2 to 5 of 16). If the halves differ, they are drawn in turn, 16 frames each
void fs_blinkhalf(u32 frame, u32 *f)
{
	if (fs_turn & 7 << DIFFER)
	{
		BL_EACH = (BL_EACH & 0xFC000000) | 15;
		other_half(frame, 12);
	}
}

//Zelda - Oracle of Seasons, Oracle of Ages (fullscreen.s fs_w46z), one sprite DMA in 16: now is what it copies, before what is there. Has one frame more
//sprites than the other, and is one that both have behind one of those? Link in the ball, in the introduction: if only these frames are drawn, he is never
//seen, though nothing is missing. In the others he is in front, and what they do not have is added to them. So the other half is drawn from now on, but not
//if something is added now
static __attribute__((noinline)) bool covered(const u32 *now, const u32 *before, struct group *g)
{
	const u32 *const end = used(before), *b = before;
	const int work = g->work;
	bool found = false;
	if (used(now) - now >= end - before + 2)
	{
		g->work = 400;
		for (; b != end && !found; b++)
		{
			const u32 v = *b;
			const u32 *k = now, *at;
			if (!on(v) || !(at = near3(now, v, TILE)))
			{
				continue;
			}
			while (!found && (k = look_for(g, k, at - 1, v - 0x0707, 0xF0F0)))
			{
				found = !near15(before, before + 40, k[-1], TILE) && g->work > 0;
			}
		}
		g->work = work;
	}
	return found;
}

void fs_blinkcovered(const u32 *now, const u32 *before, u32 frame, u32 *f)
{
	struct group *g = (struct group*)(f + 11);
	if (BL_TILL - frame > 64 && (covered(now, before, g) || covered(before, now, g)))
	{
		other_half(frame, 40);
	}
}

//now: this frame's list, before: the one left out, last: the one of two frames before, f: BL_NEW. Returns the one to draw (it is where last was), or 0:
//nothing to add
const u32 *fs_blinkfind(const u32 *now, const u32 *before, u32 *last, u32 *f)
{
	struct group *g = (struct group*)(f + 11);
	const u32 frame = g->frame, stamp = g->work;	//(FS_STAMP: the last frame drawn)
	const bool first = BL_TILL - frame > 64;
	bool aligned = false;
	int i, j;
	if (((frame << 12) - stamp) >> 12 >= 4 && (frame - 2 & 15) < 8)
	{
		other_two(now, last, frame, f);			//(twice in 16 frames, though something else may blink)
		if (BL_TILL == frame && !(BL_ONCE[0] | BL_ONCE[1] | BL_OK[0] | BL_OK[1]))
		{
			return 0;							//(this one was looked at only for that)
		}
	}
	if (BL_NOT - frame - 1 < 128)
	{
		return 0;
	}
	if (first || (stamp >> 12 ^ frame) & 1)
	{
		//The marks of the last time are too old: a bubble of Bubble Bobble (U) stayed one that had only moved. Or the last frame drawn was of the other
		//kind (one came late): the bits are of the places in the other list. Top Rank Tennis: the letters in the middle, two places further on, seemed
		//to have moved, and the player at the back was gone for two seconds. (key: what to add is chosen anew. Choplifter II's title was half there
		//for one picture)
		for (i = 2; i < 8; i++)
		{
			f[i] = 0;
		}
		BL_ADD[0] = BL_ADD[1] = g->key = g->misses = g->taken = 0;
	}
	if (first)
	{
		BL_EACH = (BL_EACH & 0x3FFFFFF) == 15 ? 15 : 31;	//(15: a game that had a figure of the other frames before)
	}
	BL_EACH += 1 << 26;
	g->work = 2000;
	if (g->misses < 4 || !(BL_EACH >> 26 & (g->misses < 16 ? 3 : 15)))	//(if they do not go together again and again, only now and then)
	{
		aligned = align(now, before, last, f);
	}
	if (aligned)
	{
		g->misses = 0;
		if (!(f[0] | f[1]))					//(nothing new, most often)
		{
			return 0;
		}
		jumping(now, before, last, f);
		if (!(f[0] | f[1]))
		{
			return 0;
		}
	}
	else
	{
		if (!g->misses++)					//(the marks of a list that went together: fs_blinkold did not look at these)
		{
			for (i = 2; i < 8; i++)
			{
				f[i] = 0;
			}
		}
		if (!look(now, before, last, f))
		{
			return 0;
		}
		search(now, before, last, f);
	}
	if (first)
	{
		//Something does: it is looked for until the next frame is drawn, if that takes as long as this one did (NBA Hoopz: 5 or 6, and a player is
		//there in every second only) and 2 more. If it comes to nothing, that is done less often
		const u32 n = ((frame << 12) - stamp + 0xC00) >> 12;	//(its lower bits)
		BL_TILL = frame + 2 + (n > 8 ? 8 : n);
	}
	if (!(BL_OK[0] | BL_OK[1]))
	{
		return 0;
	}
	BL_TILL = frame + 64;
	{
		const u32 w = key(before, f, frame);
		if (g->key != w)
		{
			choose(last, now, before, f, aligned);
			g->key = key(before, f, frame);
		}
	}
	if (g->tight & FULL)
	{
		other_half(frame, 16);				//(often all of them fit into those: Boxing has 38 sprites in the even frames, 27 in the odd ones)
	}
	j = g->taken;
	if (!j)
	{
		return 0;
	}
	//This frame's, and those from the last one on where there is room (those off the screen to the side only count for the 10 of a line on a Game Boy)
	{
		const u32 *b = before + 40, *n = now + 40;
		u32 *to = last + 40, add = BL_ADD[1] << 24;
		const u32 tight = g->tight & TIGHT;
		for (i = 39; i >= 0; i--)
		{
			u32 w = *--n;
			if (!on(w) || (tight && !shows(w, g->mode, 1)))
			{
				w = 0;
				if (j)
				{
					j--;
					while (!(add >> 31))
					{
						add <<= 1;
						if (--b == before + 32)
						{
							add = BL_ADD[0];
						}
					}
					w = *--b;
					add <<= 1;
					if (b == before + 32)
					{
						add = BL_ADD[0];
					}
				}
			}
			*--to = w;
		}
	}
	if (j)									//(more of its own since then)
	{
		g->key = 0;
		return 0;
	}
	BL_EACH &= ~16;							//(15)
	return last;
}
