/*
 * TRAIL TO OREGON - a 10-day wagon journey for the Apple-1
 *
 * Text-only: no pictures and no hunting. You outfit a wagon, then make
 * one decision per day (travel, rest, trade, change pace or rations)
 * while illness, broken wagons, weather and river crossings work against
 * you. The 240-mile route takes about 10 days at a steady pace. You must
 * reach the Willamette Valley within 12 days or your land claim lapses.
 *
 * Written for cc65 (C89). Screen is 40 columns, uppercase only, so every
 * line of text below is kept under 40 characters.
 */
#include <string.h>
#include "io.h"

#define NP      5       /* people in the party            */
#define GOAL    240     /* miles to the Willamette Valley */
#define LIMIT   12      /* days before the claim lapses   */

/* supplies */
#define I_OXEN  0
#define I_FOOD  1
#define I_CLOTH 2
#define I_PARTS 3
#define I_MEDS  4

/* weather */
#define W_COLD  0
#define W_COOL  1
#define W_WARM  2
#define W_HOT   3
#define W_RAIN  4
#define W_STORM 5
#define W_SNOW  6

/* ailments; index 0 means healthy */
#define A_INJURY 6
#define A_EXHAUST 9
#define A_STARVE 10

/* landmark kinds */
#define T_SIGHT  0
#define T_RIVER  1
#define T_FORT   2
#define T_DALLES 3

#define NLM 11

/* ---------------------------------------------------------------- data */

static const unsigned lm_mi[NLM] = {
    0, 20, 45, 75, 100, 130, 150, 170, 190, 210, 225
};
static const unsigned char lm_ty[NLM] = {
    T_SIGHT, T_RIVER, T_FORT, T_SIGHT, T_FORT, T_SIGHT,
    T_RIVER, T_FORT, T_RIVER, T_SIGHT, T_DALLES
};
static const char * const lm_nm[NLM] = {
    "INDEPENDENCE",
    "THE KANSAS RIVER",
    "FORT KEARNY",
    "CHIMNEY ROCK",
    "FORT LARAMIE",
    "SOUTH PASS",
    "THE GREEN RIVER",
    "FORT HALL",
    "THE SNAKE RIVER",
    "THE BLUE MOUNTAINS",
    "THE DALLES"
};
static const char * const lm_ds[NLM] = {
    "",
    "BROWN WATER RUNS FAST BETWEEN\nCOTTONWOOD BANKS.",
    "A SOD-AND-TIMBER ARMY POST ON THE\nPLATTE. SOLDIERS SELL SUPPLIES.",
    "A SPIRE OF CLAY RISES FROM THE\nPLAIN LIKE A LONELY CHURCH STEEPLE.",
    "ADOBE WALLS AND A BUSY TRADING ROOM.\nTHE LAST GOOD STORE FOR WEEKS.",
    "THE GREAT DIVIDE. FROM HERE ON, THE\nRIVERS RUN TOWARD THE PACIFIC.",
    "COLD, CLEAR, AND DEEPER THAN IT\nLOOKS FROM THE BANK.",
    "WHITEWASHED WALLS ON THE SNAKE RIVER\nPLAIN. PRICES ARE STEEP HERE.",
    "BLACK ROCK BANKS AND A CURRENT THAT\nPULLS HARD AT THE WAGON WHEELS.",
    "PINE FORESTS AND STEEP GRADES. THE\nWAGON GROANS ON EVERY DOWNHILL.",
    "THE WAGON ROAD ENDS AT THE COLUMBIA.\nYOU MUST CHOOSE A WAY WEST."
};

static const char * const wx_nm[] = {
    "COLD", "COOL", "WARM", "HOT", "RAINY", "STORMY", "SNOWY"
};
static const char * const ails[] = {
    "", "DYSENTERY", "CHOLERA", "MEASLES", "TYPHOID", "A FEVER",
    "A BROKEN ARM", "A BROKEN LEG", "A SNAKEBITE",
    "EXHAUSTION", "STARVATION"
};
static const char * const mon_nm[] = {
    "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST"
};
static const char * const pace_nm[] = {
    "", "STEADY", "STRENUOUS", "GRUELING"
};
static const char * const rat_nm[] = {
    "", "FILLING", "MEAGER", "BARE BONES"
};
static const char * const item1[] = {
    "OX", "LB OF FOOD", "SET OF CLOTHING", "SPARE PART", "MEDICINE KIT"
};
static const char * const itemn[] = {
    "OXEN", "LBS OF FOOD", "SETS OF CLOTHING", "SPARE PARTS",
    "MEDICINE KITS"
};
static const char * const shop_nm[] = {
    "OXEN, PER YOKE", "FOOD, PER LB", "CLOTHING, SET", "SPARE PART",
    "MEDICINE KIT"
};
static const char * const defnames[NP] = {
    "JOHN", "SARAH", "HENRY", "EMMA", "SAMUEL"
};

/* prices in cents; oxen are sold two to a yoke */
static const unsigned price[5] = { 4000, 20, 1000, 1000, 1500 };

static const unsigned char pace_mi[4]   = { 0, 26, 32, 38 };
static const unsigned char pace_loss[4] = { 0, 2, 4, 7 };
static const unsigned char rat_loss[4]  = { 0, 0, 3, 6 };
static const unsigned char rat_food[4]  = { 0, 5, 3, 2 };

/* --------------------------------------------------------------- state */

static char names[NP][9];
static unsigned char hp[NP];    /* 0 = dead, 100 = perfect */
static unsigned char ill[NP];   /* ailment index or 0      */
static unsigned inv[5];
static unsigned money;
static unsigned miles;
static unsigned char day, month, mday, pace, rations, weather, prof;
static unsigned char lm, traded, starving, over, won, road;
static char buf[16];
static unsigned rng = 0xACE1;

/* -------------------------------------------------------------- output */

static void pr(const char *s)
{
    while (*s) {
        io_putc(*s++);
    }
}

static void nl(void)
{
    io_putc('\n');
}

static void prl(const char *s)
{
    pr(s);
    nl();
}

static void prn(unsigned n)
{
    char t[6];
    unsigned char i = 0;
    do {
        t[i++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    while (i) {
        io_putc(t[--i]);
    }
}

static void prcents(unsigned c)
{
    prn(c / 100);
    io_putc('.');
    c %= 100;
    io_putc((char)('0' + c / 10));
    io_putc((char)('0' + c % 10));
}

static void pritem(unsigned char it, unsigned n)
{
    prn(n);
    io_putc(' ');
    pr(n == 1 ? item1[it] : itemn[it]);
}

static void prdate(void)
{
    pr(mon_nm[month]);
    io_putc(' ');
    prn(mday);
    pr(", 1848");
}

/* ------------------------------------------------------- random + input */

static unsigned rnd(unsigned n)
{
    rng ^= rng << 7;
    rng ^= rng >> 9;
    rng ^= rng << 8;
    return rng % n;
}

static void input(void)
{
    io_readline(buf, 15);
    rng ^= io_seed();
    if (!rng) {
        rng = 0xACE1;
    }
}

static unsigned getnum(void)
{
    unsigned v = 0;
    unsigned char i = 0, ok = 0;
    input();
    while (buf[i] == ' ') {
        ++i;
    }
    while (buf[i] >= '0' && buf[i] <= '9') {
        if (v < 6000) {
            v = v * 10 + (buf[i] - '0');
        }
        ++i;
        ok = 1;
    }
    return ok && !buf[i] ? v : 0xFFFF;
}

static unsigned char choose(unsigned char lo, unsigned char hi)
{
    unsigned v;
    for (;;) {
        pr("CHOICE? ");
        v = getnum();
        if (v >= lo && v <= hi) {
            return (unsigned char)v;
        }
        pr("ENTER ");
        prn(lo);
        pr(" TO ");
        prn(hi);
        prl(".");
    }
}

static unsigned char yes(void)
{
    for (;;) {
        pr(" (Y/N)? ");
        input();
        if (buf[0] == 'Y') {
            return 1;
        }
        if (buf[0] == 'N') {
            return 0;
        }
    }
}

static void wait_ret(void)
{
    pr("PRESS RETURN ");
    input();
}

/* -------------------------------------------------------------- party */

static unsigned char alive(void)
{
    unsigned char i, c = 0;
    for (i = 0; i < NP; ++i) {
        if (hp[i]) {
            ++c;
        }
    }
    return c;
}

/* a random living member; only call while someone is alive */
static unsigned char pick(void)
{
    unsigned char i, k = (unsigned char)rnd(alive());
    for (i = 0; i < NP; ++i) {
        if (hp[i]) {
            if (!k) {
                return i;
            }
            --k;
        }
    }
    return 0;
}

static const char *hword(unsigned char h)
{
    if (h >= 70) return "GOOD";
    if (h >= 45) return "FAIR";
    if (h >= 20) return "POOR";
    return "VERY POOR";
}

static unsigned char avg_hp(void)
{
    unsigned t = 0;
    unsigned char i, a = alive();
    for (i = 0; i < NP; ++i) {
        t += hp[i];
    }
    return a ? (unsigned char)(t / a) : 0;
}

static void hurt(unsigned char i, unsigned char n)
{
    hp[i] = hp[i] > n ? hp[i] - n : 1;
}

static void sicken(unsigned char i, unsigned char a)
{
    if (!hp[i] || ill[i]) {
        return;
    }
    ill[i] = a;
    pr(names[i]);
    pr(" HAS ");
    pr(ails[a]);
    prl(".");
    if (inv[I_MEDS]) {
        pr("USE A MEDICINE KIT");
        if (yes()) {
            --inv[I_MEDS];
            if (rnd(100) < 75) {
                ill[i] = 0;
                prl("THE TREATMENT WORKS.");
            } else {
                hp[i] = hp[i] > 90 ? 100 : hp[i] + 10;
                prl("IT HELPS A LITTLE.");
            }
        }
    }
}

static void drown(void)
{
    unsigned char i;
    if (!alive()) {
        return;
    }
    i = pick();
    hp[i] = 0;
    ill[i] = 0;
    pr(names[i]);
    prl(" HAS DROWNED.");
    if (!alive()) {
        over = 1;
    }
}

/* lose a share of every supply, then list what is gone */
static void lose(unsigned char pct)
{
    unsigned char i, any = 0;
    unsigned n;
    for (i = 0; i < 5; ++i) {
        n = (unsigned)((unsigned long)inv[i] * pct / 100);
        if (!n && inv[i] && rnd(2)) {
            n = 1;
        }
        if (n) {
            if (!any) {
                prl("YOU LOST:");
                any = 1;
            }
            inv[i] -= n;
            pr("  ");
            pritem(i, n);
            nl();
        }
    }
    if (!any) {
        prl("LUCKILY, NOTHING WAS LOST.");
    }
}

/* -------------------------------------------------------- day passing */

static void new_weather(void)
{
    signed char w = (signed char)month;
    unsigned char r = (unsigned char)rnd(10);
    if (miles >= 120) {
        --w; /* the high country runs colder */
    }
    if (r < 2) {
        weather = w < 0 ? W_SNOW : W_RAIN;
    } else if (r == 2) {
        weather = w < 0 ? W_SNOW : W_STORM;
    } else {
        w += (signed char)rnd(3) - 1;
        weather = w <= 0 ? W_COLD : w == 1 ? W_COOL : w <= 3 ? W_WARM : W_HOT;
    }
}

static void end_day(unsigned char resting)
{
    unsigned char i, a = alive(), loss, gain, cause;
    unsigned need = (unsigned)a * rat_food[rations];

    if (inv[I_FOOD] >= need) {
        inv[I_FOOD] -= need;
        starving = 0;
    } else {
        inv[I_FOOD] = 0;
        starving = 1;
        prl("THERE IS NOT ENOUGH FOOD TO EAT!");
    }

    for (i = 0; i < NP; ++i) {
        if (!hp[i]) {
            continue;
        }
        loss = resting ? 0 : pace_loss[pace];
        loss += rat_loss[rations];
        switch (weather) {
        case W_HOT:  loss += 2; break;
        case W_RAIN: loss += 1; break;
        case W_COLD: loss += inv[I_CLOTH] >= a ? 1 : 4; break;
        case W_SNOW: loss += inv[I_CLOTH] >= a ? 2 : 7; break;
        }
        if (starving) loss += 10;
        if (!inv[I_OXEN] && !resting) loss += 3;
        if (ill[i]) loss += 7;
        gain = resting ? 10 : 0;
        if (rations == 1) gain += 2;
        if (pace == 1 && !ill[i]) gain += 1;

        if (gain >= loss) {
            gain -= loss;
            hp[i] = hp[i] + gain > 100 ? 100 : hp[i] + gain;
        } else {
            loss -= gain;
            if (hp[i] > loss) {
                hp[i] -= loss;
            } else {
                cause = ill[i] ? ill[i] : starving ? A_STARVE : A_EXHAUST;
                hp[i] = 0;
                ill[i] = 0;
                pr(names[i]);
                pr(" HAS DIED OF ");
                pr(ails[cause]);
                prl(".");
            }
        }
    }

    for (i = 0; i < NP; ++i) {
        if (!hp[i]) {
            continue;
        }
        if (ill[i]) {
            if (rnd(100) < (resting ? 40 : 15)) {
                ill[i] = 0;
                pr(names[i]);
                prl(" IS FEELING BETTER.");
            }
        } else if (hp[i] < 40 && rnd(100) < 10) {
            sicken(i, (unsigned char)(1 + rnd(5)));
        }
    }

    ++day;
    if (++mday > 31 - (month & 1)) { /* MAR 31, APR 30, MAY 31... */
        mday = 1;
        ++month;
    }
    traded = 0;
    new_weather();
    if (!alive()) {
        over = 1;
    }
}

/* ------------------------------------------------------- daily events */

static unsigned event(unsigned m)
{
    unsigned char r = (unsigned char)rnd(100), i;
    unsigned n;

    if (pace == 3) r = r >= 8 ? r - 8 : 0;
    else if (pace == 2) r = r >= 3 ? r - 3 : 0;

    if (r < 8) {
        sicken(pick(), (unsigned char)(1 + rnd(5)));
    } else if (r < 12) {
        i = pick();
        hurt(i, 10);
        sicken(i, (unsigned char)(A_INJURY + rnd(3)));
    } else if (r < 16) {
        if (inv[I_OXEN]) {
            --inv[I_OXEN];
            prl("ONE OF YOUR OXEN HAS DIED.");
        }
    } else if (r < 22) {
        pr("A WAGON ");
        pr(r < 18 ? "WHEEL" : r < 20 ? "AXLE" : "TONGUE");
        prl(" HAS BROKEN.");
        if (inv[I_PARTS]) {
            --inv[I_PARTS];
            prl("YOU FIT A SPARE AND MOVE ON.");
        } else {
            prl("WITH NO SPARE, REPAIRS TAKE ALL DAY.");
            m = 0;
        }
    } else if (r < 25) {
        prl("A THIEF RAIDED THE WAGON AT NIGHT.");
        if (inv[I_CLOTH] && rnd(2)) {
            --inv[I_CLOTH];
            prl("A SET OF CLOTHING IS GONE.");
        } else {
            n = 10 + rnd(4) * 10;
            if (n > inv[I_FOOD]) n = inv[I_FOOD];
            inv[I_FOOD] -= n;
            pr("HE TOOK ");
            pritem(I_FOOD, n);
            prl(".");
        }
    } else if (r < 29) {
        n = 10 + rnd(3) * 10;
        inv[I_FOOD] += n;
        pr("YOU GATHER WILD BERRIES: +");
        pritem(I_FOOD, n);
        nl();
    } else if (r < 32) {
        i = pick();
        hurt(i, 10);
        pr(names[i]);
        prl(" DRANK BAD WATER.");
    } else if (r < 35) {
        n = 4 + rnd(8);
        if (n > m) n = m;
        m -= n;
        pr("YOU LOSE THE TRAIL. ");
        prn(n);
        prl(" MILES WASTED.");
    } else if (r < 38) {
        i = (unsigned char)(1 + rnd(4));
        n = i == I_FOOD ? 20 + rnd(3) * 10 : 1;
        inv[i] += n;
        prl("YOU FIND AN ABANDONED WAGON.");
        pr("INSIDE: ");
        pritem(i, n);
        nl();
    } else if (r < 41) {
        prl("A HAILSTORM PINS YOU DOWN FOR\nHALF THE DAY.");
        m /= 2;
    } else if (r < 44) {
        if (m) {
            m += 6;
            prl("A LOCAL GUIDE SHOWS YOU A SHORTER\nWAY: +6 MILES.");
        }
    } else if (r < 46) {
        prl("FIRE IN THE WAGON!");
        lose(15);
    }
    return m;
}

/* -------------------------------------------------------------- store */

static void store(unsigned char mark, unsigned char first)
{
    unsigned char c;
    unsigned q, each, dollars, cap;

    for (;;) {
        nl();
        prl(first ? "--- HADLEY'S OUTFITTERS ---" : "--- FORT TRADING POST ---");
        pr("YOU HAVE $");
        prn(money);
        nl();
        for (c = 0; c < 5; ++c) {
            io_putc((char)('1' + c));
            io_putc(' ');
            pr(shop_nm[c]);
            pr(" $");
            prcents((unsigned)((unsigned long)price[c] * mark / 100));
            pr(" (");
            prn(inv[c]);
            prl(")");
        }
        prl("6 LEAVE THE STORE");
        c = choose(1, 6);
        if (c == 6) {
            if (first && inv[I_OXEN] < 2) {
                prl("YOU NEED AT LEAST ONE YOKE OF OXEN.");
                continue;
            }
            return;
        }
        --c;
        pr(c == I_OXEN ? "HOW MANY YOKES? " : c == I_FOOD ? "HOW MANY POUNDS? " : "HOW MANY? ");
        q = getnum();
        if (q == 0xFFFF || !q) {
            continue;
        }
        cap = c == I_FOOD ? 2000 : c == I_OXEN ? 20 : 99;
        if ((c == I_OXEN ? q * 2 : q) + inv[c] > cap || q > 2000) {
            prl("THE WAGON CANNOT HOLD THAT MUCH.");
            continue;
        }
        each = (unsigned)((unsigned long)price[c] * mark / 100);
        dollars = (unsigned)(((unsigned long)each * q + 99) / 100);
        if (dollars > money) {
            prl("YOU CANNOT AFFORD THAT.");
            continue;
        }
        money -= dollars;
        inv[c] += c == I_OXEN ? q * 2 : q;
    }
}

/* ------------------------------------------------------- landmarks */

static void river(void)
{
    unsigned char depth, c;
    unsigned width;

    depth = (unsigned char)(2 + rnd(5));
    if (weather == W_RAIN || weather == W_STORM) {
        ++depth;
    }
    width = 150 + rnd(40) * 10;

    for (;;) {
        pr("IT IS ");
        prn(width);
        pr(" FEET ACROSS AND ");
        prn(depth);
        prl(" FEET DEEP.");
        prl("1 FORD THE RIVER");
        prl("2 CAULK THE WAGON AND FLOAT IT");
        prl("3 PAY $10 FOR THE FERRY");
        prl("4 WAIT A DAY FOR BETTER WATER");
        c = choose(1, 4);
        if (c == 4) {
            end_day(1);
            if (over) {
                return;
            }
            if (depth > 2 && rnd(3)) {
                --depth;
            } else {
                ++depth;
            }
            pr("A DAY PASSES. IT IS ");
            prdate();
            prl(".");
            continue;
        }
        if (c == 3) {
            if (money < 10) {
                prl("YOU CANNOT AFFORD THE FERRY.");
                continue;
            }
            money -= 10;
            prl("THE FERRY CARRIES YOU OVER SAFELY.");
            return;
        }
        if (c == 1) {
            if (depth <= 2) {
                prl("THE OXEN SPLASH ACROSS EASILY.");
            } else if (depth <= 4) {
                if (rnd(100) < 40) {
                    prl("WATER POURS INTO THE WAGON BED.");
                    lose(15);
                } else {
                    prl("YOU MAKE IT ACROSS, SOAKED.");
                }
            } else if (rnd(100) < 70) {
                prl("THE CURRENT TIPS THE WAGON OVER!");
                lose(40);
                if (rnd(100) < 35) {
                    drown();
                }
            } else {
                prl("SOMEHOW YOU STRUGGLE ACROSS.");
            }
            return;
        }
        if (depth < 3) {
            prl("TOO SHALLOW TO FLOAT. YOU DRAG THE\nWAGON ACROSS THE GRAVEL.");
        } else if (rnd(100) < 20) {
            prl("THE WAGON SPINS AND OVERTURNS!");
            lose(30);
            if (rnd(100) < 30) {
                drown();
            }
        } else {
            prl("THE WAGON FLOATS ACROSS NICELY.");
        }
        return;
    }
}

static void dalles(void)
{
    unsigned char c, r;
    prl("1 RAFT DOWN THE COLUMBIA RIVER");
    prl("2 PAY $15 FOR THE BARLOW TOLL ROAD");
    prl("  (SAFER, BUT ONE MORE DAY)");
    for (;;) {
        c = choose(1, 2);
        if (c == 2 && money < 15) {
            prl("YOU CANNOT PAY THE TOLL.");
            continue;
        }
        break;
    }
    if (c == 1) {
        prl("YOU LASH THE WAGON TO A LOG RAFT\nAND PUSH OFF INTO THE CURRENT.");
        r = (unsigned char)rnd(100);
        if (r < 55) {
            prl("THE RIVER CARRIES YOU SWIFTLY AND\nSAFELY DOWNSTREAM.");
        } else if (r < 82) {
            prl("THE RAFT SLAMS INTO A ROCK!");
            lose(30);
        } else {
            prl("THE RAFT FLIPS IN THE RAPIDS!");
            lose(50);
            drown();
        }
    } else {
        money -= 15;
        prl("YOU PAY THE TOLL AND START UP THE\nMUDDY TRACK AROUND MOUNT HOOD.");
        road = 1;
    }
    miles = GOAL;
}

/* returns 1 when the trip is finished */
static unsigned char arrive(void)
{
    unsigned char t = lm_ty[lm];
    nl();
    pr("YOU HAVE REACHED ");
    pr(lm_nm[lm]);
    prl(".");
    prl(lm_ds[lm]);
    if (t == T_RIVER) {
        river();
        if (over) {
            return 1;
        }
    } else if (t == T_FORT) {
        pr("VISIT THE STORE");
        if (yes()) {
            store((unsigned char)(lm == 2 ? 125 : lm == 4 ? 150 : 175), 0);
        }
    } else if (t == T_DALLES) {
        dalles();
        return 1;
    }
    ++lm;
    return 0;
}

/* ------------------------------------------------------- the day menu */

static unsigned day_miles(void)
{
    unsigned m = pace_mi[pace];
    unsigned char o = (unsigned char)inv[I_OXEN];
    if (!o) {
        return 8; /* walking beside a hand-pulled wagon */
    }
    if (o < 4) {
        m = m * (o == 1 ? 40 : o == 2 ? 65 : 80) / 100;
    }
    if (weather == W_RAIN) m = m * 4 / 5;
    else if (weather == W_STORM) m = m * 3 / 5;
    else if (weather == W_SNOW) m /= 2;
    return m;
}

static void day_head(void)
{
    nl();
    pr("- ");
    prdate();
    prl(" -");
}

static void travel(void)
{
    unsigned m, step;

    day_head();
    if (!inv[I_OXEN]) {
        prl("WITH NO OXEN, YOU PULL THE WAGON\nBY HAND.");
    }
    m = event(day_miles());
    if (over) {
        return;
    }
    pr("YOU COVER ");
    prn(m);
    prl(" MILES TODAY.");
    while (m) {
        step = lm_mi[lm] - miles;
        if (step > m) {
            step = m;
        }
        miles += step;
        m -= step;
        if (miles == lm_mi[lm] && arrive()) {
            break;
        }
    }
    if (over) {
        return;
    }
    end_day(0);
    if (road && !over) {
        day_head();
        prl("THE TOLL ROAD IS STEEP AND SLOW.");
        event(0);
        end_day(0);
    }
    if (miles >= GOAL && !over && day - 1 <= LIMIT) {
        won = 1;
    }
}

static void rest(void)
{
    day_head();
    prl("YOU MAKE CAMP AND REST ALL DAY.");
    if (rnd(100) < 5) {
        event(0);
    }
    end_day(1);
}

static void trade(void)
{
    unsigned char g, t;
    unsigned gq, tq;

    if (traded) {
        prl("NO ONE ELSE WANTS TO TRADE TODAY.");
        return;
    }
    traded = 1;
    if (!rnd(4)) {
        prl("YOU FIND NO ONE WILLING TO TRADE.");
        return;
    }
    g = (unsigned char)rnd(5);
    do {
        t = (unsigned char)rnd(5);
    } while (t == g);
    gq = g == I_FOOD ? 20 + rnd(4) * 10 : g == I_CLOTH ? 1 + rnd(2) : 1;
    tq = t == I_FOOD ? 20 + rnd(4) * 10 : t == I_CLOTH ? 1 + rnd(2) : 1;
    prl("A TRAVELER OFFERS YOU");
    pr("  ");
    pritem(g, gq);
    nl();
    prl("IN EXCHANGE FOR");
    pr("  ");
    pritem(t, tq);
    nl();
    pr("ACCEPT");
    if (!yes()) {
        return;
    }
    if (inv[t] < tq) {
        prl("YOU DON'T HAVE ENOUGH TO TRADE.");
        return;
    }
    inv[t] -= tq;
    inv[g] += gq;
    prl("IT'S A DEAL.");
}

static void show_party(void)
{
    unsigned char i, n;
    nl();
    prl("YOUR PARTY:");
    for (i = 0; i < NP; ++i) {
        pr("  ");
        pr(names[i]);
        for (n = (unsigned char)strlen(names[i]); n < 10; ++n) {
            io_putc(' ');
        }
        if (!hp[i]) {
            prl("DEAD");
            continue;
        }
        pr(hword(hp[i]));
        if (ill[i]) {
            pr(", ");
            pr(ails[ill[i]]);
        }
        nl();
    }
    prl("SUPPLIES:");
    for (i = 0; i < 5; ++i) {
        pr("  ");
        pritem(i, inv[i]);
        nl();
    }
    pr("  CASH: $");
    prn(money);
    nl();
    wait_ret();
}

static void status(void)
{
    nl();
    pr("DAY ");
    prn(day);
    pr(" OF ");
    prn(LIMIT);
    pr(": ");
    prdate();
    nl();
    pr("WEATHER: ");
    pr(wx_nm[weather]);
    pr("  HEALTH: ");
    prl(hword(avg_hp()));
    pr("FOOD: ");
    prn(inv[I_FOOD]);
    pr(" LBS  PACE: ");
    prl(pace_nm[pace]);
    pr("RATIONS: ");
    prl(rat_nm[rations]);
    pr("MILES: ");
    prn(miles);
    pr(" DONE, ");
    prn(GOAL - miles);
    prl(" TO GO");
    pr("NEXT: ");
    pr(lm_nm[lm]);
    pr(" (");
    prn(lm_mi[lm] - miles);
    prl(" MI)");
}

static void day_menu(void)
{
    status();
    prl("1 CONTINUE ON THE TRAIL");
    prl("2 CHECK PARTY AND SUPPLIES");
    prl("3 CHANGE PACE");
    prl("4 CHANGE FOOD RATIONS");
    prl("5 STOP AND REST FOR A DAY");
    prl("6 LOOK FOR SOMEONE TO TRADE WITH");
    switch (choose(1, 6)) {
    case 1:
        travel();
        break;
    case 2:
        show_party();
        break;
    case 3:
        prl("1 STEADY    (26 MI/DAY, EASY)");
        prl("2 STRENUOUS (32 MI/DAY, TIRING)");
        prl("3 GRUELING  (38 MI/DAY, BRUTAL)");
        pace = choose(1, 3);
        break;
    case 4:
        prl("1 FILLING    (5 LBS EACH PER DAY)");
        prl("2 MEAGER     (3 LBS, SLOW HUNGER)");
        prl("3 BARE BONES (2 LBS, REAL HUNGER)");
        rations = choose(1, 3);
        break;
    case 5:
        rest();
        break;
    case 6:
        trade();
        break;
    }
}

/* ----------------------------------------------------- start and end */

static void setup(void)
{
    unsigned char i;

    memset(inv, 0, sizeof inv);
    memset(ill, 0, sizeof ill);
    for (i = 0; i < NP; ++i) {
        hp[i] = 100;
    }
    miles = 0;
    lm = 1;
    day = 1;
    mday = 1;
    pace = 1;
    rations = 1;
    traded = starving = over = won = road = 0;

    nl();
    prl("=======================================");
    prl("            TRAIL TO OREGON");
    prl("     A 10-DAY JOURNEY FOR THE APPLE-1");
    prl("=======================================");
    nl();
    prl("IT IS 1848. YOUR FAMILY HAS SOLD THE");
    prl("FARM FOR A WAGON AND A LAND CLAIM IN");
    prl("OREGON'S WILLAMETTE VALLEY, 240 MILES");
    pr("WEST. THE CLAIM IS HELD ONLY ");
    prn(LIMIT);
    prl(" DAYS.");
    nl();
    prl("WHO ARE YOU?");
    prl("1 BANKER FROM BOSTON  ($800)");
    prl("2 CARPENTER FROM OHIO ($500)");
    prl("3 FARMER FROM ILLINOIS ($300)");
    prl("POORER TRAVELERS EARN MORE POINTS.");
    prof = choose(1, 3);
    money = prof == 1 ? 800 : prof == 2 ? 500 : 300;

    nl();
    for (i = 0; i < NP; ++i) {
        if (!i) {
            pr("NAME OF THE WAGON LEADER? ");
        } else {
            pr("NAME OF PARTY MEMBER ");
            prn(i + 1);
            pr("? ");
        }
        io_readline(names[i], 8);
        rng ^= io_seed();
        if (!rng) rng = 0xACE1;
        if (!names[i][0]) {
            strcpy(names[i], defnames[i]);
        }
    }

    nl();
    prl("WHEN WILL YOU LEAVE?");
    prl("1 MARCH  2 APRIL  3 MAY");
    prl("4 JUNE   5 JULY");
    prl("EARLY MEANS COLD; LATE MEANS HEAT.");
    month = (unsigned char)(choose(1, 5) - 1);
    new_weather();

    nl();
    prl("BEFORE LEAVING, BUY SUPPLIES. YOU");
    prl("NEED A YOKE OR TWO OF OXEN, ABOUT");
    prl("250 LBS OF FOOD, A SET OF CLOTHES");
    prl("EACH, SPARE PARTS AND MEDICINE.");
    wait_ret();
    store(100, 1);
    nl();
    pr("YOU LEAVE INDEPENDENCE ON ");
    prdate();
    prl(".");
}

static void finish(void)
{
    unsigned char i;
    unsigned pts = 0;

    nl();
    if (won) {
        prl("=======================================");
        prl("YOU HAVE REACHED THE WILLAMETTE VALLEY!");
        prl("=======================================");
        pr("ARRIVED ");
        prdate();
        pr(" AFTER ");
        prn(day - 1);
        prl(" DAYS.");
        nl();
        for (i = 0; i < NP; ++i) {
            if (hp[i]) {
                pts += hp[i] >= 70 ? 500 : hp[i] >= 45 ? 400 : hp[i] >= 20 ? 300 : 200;
            }
        }
        pr("SURVIVORS: ");
        prn(alive());
        pr(" OF ");
        prn(NP);
        nl();
        pts += inv[I_OXEN] * 4 + inv[I_FOOD] / 25 + inv[I_CLOTH] * 2 +
               inv[I_PARTS] * 2 + inv[I_MEDS] * 5 + money / 5;
        pr("POINTS: ");
        prn(pts);
        pr(" X ");
        prn(prof);
        pr(" = ");
        prn(pts * prof);
        nl();
    } else if (over) {
        prl("YOUR WHOLE PARTY HAS PERISHED ON");
        prl("THE TRAIL. NO ONE REACHES OREGON.");
    } else {
        prl("TOO LATE! YOUR LAND CLAIM HAS LAPSED");
        prl("AND ANOTHER FAMILY NOW OWNS IT.");
        if (miles >= GOAL) {
            prl("YOU ARRIVED ONE DAY TOO LATE.");
        } else {
            pr("YOU WERE ");
            prn(GOAL - miles);
            prl(" MILES SHORT.");
        }
    }
}

int main(void)
{
    io_init();
    rng ^= io_seed();
    if (!rng) rng = 0xACE1;
    for (;;) {
        setup();
        for (;;) {
            if (over || won) {
                break;
            }
            if (day > LIMIT) {
                break;
            }
            day_menu();
        }
        finish();
        nl();
        pr("PLAY AGAIN");
        if (!yes()) {
            break;
        }
    }
    prl("SAFE TRAVELS.");
    return 0;
}
