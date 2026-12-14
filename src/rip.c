/* EMACS_MODES: !fill,tabstop=4,c */
/*
 * File for the fun, ends in death or a total win
 *
 * @(#)rip.c	9.0	(rdk)	 7/17/84
 */

#include <signal.h>
#include <ctype.h>
#include <sys/types.h>
#include <pwd.h>
#include <fcntl.h>
#include <sys/resource.h>
#include "rogue.h"
#include "rogue.ext"


static char *rip[] = {
"                          ____________________",
"                         /                    \\",
"                        /  Bob Kindelberger's  \\",
"                       /       Graveyard        \\",
"                      /                          \\",
"                     /       REST IN PEACE        \\",
"                    /                              \\",
"                    |                              |",
"                    |                              |",
"                    |        Destroyed by a        |",
"                    |                              |",
"                    |                              |",
"                    |                              |",
"                    |                              |",
"                    |                              |",
"                    |                              |",
"                    |                              |",
"                   *|     *     *     *     *      |*",
"            _______)\\//\\//\)//\\//)/\\//\\)/\\//\\)/\\//\\//(________",
};

#define RIP_LINES (sizeof rip / (sizeof (char *)))

char	*killname();

/*
 * death:
 *	Do something really fun when he dies
 */

#include <time.h>
death(monst)
char monst;
{
	reg char dp, *killer;
	struct tm *lt;
	time_t date;
	char buf[LINLEN];
	struct tm *localtime();

	time(&date);
	lt = localtime(&date);
	clear();
	move(3, 0);
	for (dp = 0; dp < RIP_LINES; dp++)
		printw("%s\n", rip[dp]);
	mvaddstr(10, 36 - ((strlen(whoami) + 1) / 2), whoami);
	killer = killname(monst);
	mvaddstr(12, 43, vowelstr(killer));
	mvaddstr(14, 36 - ((strlen(killer) + 1) / 2), killer);
	purse -= purse/10;
	sprintf(buf, "%d Gold Pieces", purse);
	mvaddstr(16, 36 - ((strlen(buf) + 1) / 2), buf);
	sprintf(prbuf, "%d/%d/%d", lt->tm_mon + 1, lt->tm_mday, 1900 + lt->tm_year);
	mvaddstr(18, 32, prbuf);
	move(LINES-1, 0);
	refresh();
	score(purse, KILLED, monst);
	endwin();
	byebye(0);
}

/*
 * top ten entry structure
 */
struct sc_ent {
	int sc_score;			/* gold */
	char sc_name[LINLEN];		/* players name */
	int sc_flags;			/* reason for being here */
	int sc_level;			/* dungeon level */
	int sc_uid;			/* user ID */
	unsigned char sc_monster;	/* killer */
	int sc_explvl;			/* experience level */
	long int sc_exppts;		/* experience points */
	long sc_date;			/* time this score was posted */
} top_ten[10];

char *reason[] = {
	"Killed",
	"Chickened out",
	"A Total Winner"
};
int oldpurse;

/*
 * go_on:
 *	Wait for the player under the last screens of the game: the
 *	tombstone or the quit and then the pack, and, if leave is set,
 *	for return once more.  Says whether the names were asked for.
 */
static
go_on(aflag, leave)
int aflag;
bool leave;
{
	char *packend;

	if (aflag != WINNER) {
		if (aflag == CHICKEN)
			packend = "when you chickened out";
		else
			packend = "at your untimely demise";
		mvaddstr(LINES - 1, 0, retstr);
		refresh();
		getnstr(prbuf, LINLEN - 1);
		oldpurse = purse;
		showpack(FALSE, packend);
	}
	if (!leave)
		return FALSE;
	mvaddstr(LINES - 1, 0, retstr);
	refresh();
	getnstr(prbuf, LINLEN - 1);
	return (author() || wizard) && strcmp(prbuf, "names") == 0;
}

/*
 * score:
 *	Figure score and post it.
 */
score(amount, aflag, monst)
char monst;
int amount, aflag;
{
	reg struct sc_ent *scp, *sc2;
	reg int i, fd, prflags = 0;
	reg FILE *outf;
	bool locked = TRUE;
	struct rlimit lim;
	char *why = "was kept locked";
	sigset_t set, oset;

	sigemptyset(&set);		/* not until the table is written */
	sigaddset(&set, SIGHUP);
	sigaddset(&set, SIGTERM);
	sigprocmask(SIG_BLOCK, &set, &oset);
	if (!rg_result(amount, aflag, monst))
		mvaddstr(LINES - 2, 0, "Sorry, no record of this game could be written.");
	signal(SIGHUP, SIG_IGN);
	signal(SIGINT, SIG_IGN);	/* not until the table is written */
	signal(SIGQUIT, SIG_IGN);
	/*
	 * Open file and read list
	 */
	if ((fd = scorefd) < 0 || (outf = fdopen(fd, "w")) == NULL) {
		signal(SIGINT, byebye);
		signal(SIGQUIT, byebye);
		sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
		go_on(aflag, FALSE);
		return;
	}
	lseek(fd, 0L, 0);
	for (scp = top_ten; scp < &top_ten[10]; scp++) {
		scp->sc_score = 0;
		for (i = 0; i < 80; i++)
			scp->sc_name[i] = rnd(255);
		scp->sc_flags = rnd(255);
		scp->sc_level = rnd(255);
		scp->sc_monster = rnd(255);
		scp->sc_uid = rnd(255);
		scp->sc_date = rnd(255);
	}
	if (!waswizard)
		locked = hold_sc();
	i = encread((char *) top_ten, sizeof(top_ten), fd);
	if (i < 0 && locked) {		/* a table not read is not written */
		locked = FALSE;
		why = "could not be read";
	}
	for (scp = sc2 = top_ten; scp < &top_ten[10]; scp++)
		if ((char *) (scp + 1) - (char *) top_ten <= i && scp->sc_score != 0
		  && scp->sc_flags >= 0 && scp->sc_flags <= 2)
			*sc2++ = *scp;
	while (sc2 < &top_ten[10])
		sc2++->sc_score = 0;
	/*
	 * Insert it in list if need be
	 */
	if (!waswizard && locked) {
		for (scp = top_ten; scp < &top_ten[10]; scp++)
			if (amount > scp->sc_score)
				break;
			if (scp < &top_ten[10]) {
				for (sc2 = &top_ten[9]; sc2 > scp; sc2--)
					*sc2 = *(sc2-1);
				scp->sc_score = amount;
				strcpy(scp->sc_name, whoami);
				scp->sc_flags = aflag;
				if (aflag == WINNER)
					scp->sc_level = max_level;
				else
					scp->sc_level = level;
				scp->sc_monster = monst;
				scp->sc_uid = playuid;
				scp->sc_explvl = him->s_lvl;
				scp->sc_exppts = him->s_exp;
				time(&scp->sc_date);
		}
	}
	sigfillset(&set);		/* hold every signal back meanwhile */
	sigprocmask(SIG_BLOCK, &set, (sigset_t *) NULL);
	if (!waswizard && locked
	  && !(getrlimit(RLIMIT_FSIZE, &lim) == 0 && lim.rlim_cur < sizeof top_ten)) {
		fseek(outf, 0L, 0);
		encwrite((char *) top_ten, sizeof(top_ten), outf);
		fflush(outf);
	}
	rel_sc();
	signal(SIGINT, byebye);
	signal(SIGQUIT, byebye);
	signal(SIGTERM, byebye);
	sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
	prflags = go_on(aflag, TRUE);	/* the table is written: wait now */
	clear();
	refresh();
	endwin();
#ifdef SIGTSTP
	signal(SIGTSTP, SIG_DFL);
#endif
	if (!locked)
		printf("The score file %s, and %s.\n", why,
		  waswizard ? "is left as it is" : "this score is not in it");
	showtop(prflags);		/* print top ten list */
}

/*
 * rel_sc:
 *	Let go of the lock on the score file.
 */
rel_sc()
{
	static struct flock fl;

	fl.l_type = F_UNLCK;
	fcntl(scorefd, F_SETLK, &fl);
}

/*
 * hold_sc:
 *	Lock the score file.  The lock goes when the file is closed.
 *	Return TRUE if the file could be locked.
 */
hold_sc()
{
	reg int cnt;
	static struct flock fl;

	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;
	for (cnt = 0; fcntl(scorefd, F_SETLK, &fl) < 0; cnt++) {
		if (cnt == 10)
			return FALSE;
		sleep(1);
	}
	return TRUE;
}

/*
 * showtop:
 *	Display the top ten on the screen
 */
showtop(showname)
int showname;
{
	reg int fd, i;
	char *killer;
	struct sc_ent *scp;

	if ((fd = scorefd) < 0)
		return FALSE;
	lseek(fd, 0L, 0);
	i = encread((char *) top_ten, sizeof(top_ten), fd);
	for (scp = top_ten; scp < &top_ten[10]; scp++)
		if ((char *) (scp + 1) - (char *) top_ten > i)
			scp->sc_score = 0;	/* not read whole */
	printf("Top Ten Adventurers:\nRank\tScore\tName\n");
	for (scp = top_ten; scp < &top_ten[10]; scp++) {
		if (scp->sc_score > 0
		  && scp->sc_flags >= 0 && scp->sc_flags <= 2) {
			scp->sc_name[LINLEN - 1] = '\0';
			for (i = 0; scp->sc_name[i] != '\0'; i++)
				if (scp->sc_name[i] < ' ' || scp->sc_name[i] > '~')
					scp->sc_name[i] = '?';
			printf("%d\t%d\t%s: %s\t\t--> %s on level %d",
			  (int) (scp - top_ten) + 1, scp->sc_score, scp->sc_name,
			  ctime(&scp->sc_date), reason[scp->sc_flags],
			  scp->sc_level);
			if (scp->sc_flags == KILLED) {
				killer = killname(scp->sc_monster);
				printf(" by a%s %s",vowelstr(killer), killer);
			}
			printf(" [Exp: %d/%ld]",scp->sc_explvl,scp->sc_exppts);
			if (showname) {
				struct passwd *pp, *getpwuid();

				if ((pp = getpwuid(scp->sc_uid)) == NULL)
					printf(" (%d)\n", scp->sc_uid);
				else
					printf(" (%s)\n", pp->pw_name);
			}
			else
				printf("\n");
		}
	}
	return TRUE;
}

/*
 * endwait:
 *	A hangup, a terminate or a quit under the winner's screens
 *	ends the wait there
 */
int endsig;

static
endwait(sig)
int sig;
{
	endsig = sig;
}

/*
 * total_winner:
 *	The hero made it back out alive
 */
total_winner()
{
	struct sigaction sa;

	clear();
addstr("                                                               \n");
addstr("  @   @               @   @           @          @@@  @     @  \n");
addstr("  @   @               @@ @@           @           @   @     @  \n");
addstr("  @   @  @@@  @   @   @ @ @  @@@   @@@@  @@@      @  @@@    @  \n");
addstr("   @@@@ @   @ @   @   @   @     @ @   @ @   @     @   @     @  \n");
addstr("      @ @   @ @   @   @   @  @@@@ @   @ @@@@@     @   @     @  \n");
addstr("  @   @ @   @ @  @@   @   @ @   @ @   @ @         @   @  @     \n");
addstr("   @@@   @@@   @@ @   @   @  @@@@  @@@@  @@@     @@@   @@   @  \n");
addstr("                                                               \n");
addstr("     Congratulations, you have made it to the light of day!    \n");
addstr("\nYou have joined the elite ranks of those who have escaped the\n");
addstr("Dungeons of Doom alive.  You journey home and sell all your loot at\n");
addstr("a great profit and are admitted to the fighters guild.\n");


	mvaddstr(LINES - 1, 0,spacemsg);
	refresh();
	sa.sa_handler = endwait;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	sigaction(SIGHUP, &sa, (struct sigaction *) NULL);
	sigaction(SIGTERM, &sa, (struct sigaction *) NULL);
	sigaction(SIGQUIT, &sa, (struct sigaction *) NULL);
	rg_space();
	clear();
	oldpurse = purse;
	showpack(TRUE, NULL);
	if (endsig != 0) {		/* no one is there to press return */
		close(0);
		open("/dev/null", O_RDONLY);
	}
	score(purse, WINNER, 0);
	endwin();
	byebye(0);
}

/*
 * showpack:
 *	Display the contents of the hero's pack
 */
showpack(winner, howso)
bool winner;
char *howso;
{
	reg char *iname;
	reg int cnt, worth, ch;
	reg struct linked_list *item;
	reg struct object *obj;

	idenpack();
	cnt = 1;
	clear();
	if (winner)
		mvaddstr(0, 0, "   Worth  Item");
	else
		mvprintw(0, 0, "Contents of your pack %s:\n",howso);
	ch = 'a';
	for (item = pack; item != NULL; item = next(item)) {
		obj = OBJPTR(item);
		iname = inv_name(obj, FALSE);
		if (winner) {
			worth = get_worth(obj);
			worth *= obj->o_count;
			mvprintw(cnt, 0, "  %6d  %s",worth,iname);
			purse += worth;
		}
		else {
			mvprintw(cnt, 0, "%c) %s\n",ch,iname);
			ch = npch(ch);
		}
		if (++cnt >= LINES - 2 && next(item) != NULL) {
			cnt = 1;
			mvaddstr(LINES - 1, 0, morestr);
			refresh();
			rg_space();
			clear();
		}
	}
	mvprintw(cnt + 1,0,"--- %d  Gold Pieces ---",oldpurse);
	refresh();
}

/*
 * killname:
 *	Returns what the hero was killed by.
 */
char *
killname(monst)
unsigned char monst;
{
	if (monst < MAXMONS + 1)
		return monsters[monst].m_name;
	else		/* things other than monsters */
		switch (monst) {
			case K_ARROW:	return "crooked arrow";
			case K_DART:	return "sharp dart";
			case K_BOLT:	return "jagged bolt";
			case K_POOL:	return "magic pool";
			case K_ROD:	return "exploding rod";
			case K_SCROLL:	return "burning scroll";
			case K_STONE: 	return "transmogrification to stone";
			case K_STARVE:	return "starvation";
	}
	return "Bob Kindelberger ihnp4!akgua!bcs3b2!rdk";
}
