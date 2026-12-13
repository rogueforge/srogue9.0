/* EMACS_MODES: !fill,tabstop=4,c */
/*
 * Rogue
 * Exploring the dungeons of doom
 *
 * @(#)main.c	9.0	(rdk)	 7/17/84
 */

#include <stdio.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include "rogue.h"

#ifdef ATT
#include <time.h>
#endif

#ifdef BSD
#define srand48(seed)	srandom(seed)
#define lrand48()	random()
#include <sys/time.h>
#endif

#include "rogue.ext"

#ifndef SCOREFILE
#define SCOREFILE "/usr/games/rogue_score"
#endif

main(argc, argv, envp)
char **argv;
char **envp;
{
	register char *env;
	register struct linked_list *item;
	register struct object *obj;
	struct passwd *pw;
	struct passwd *getpwuid();
	char alldone, wpt;
	char *getpass(), *crypt(), *strrchr();
	int lowtime, byebye();
	long now;

	playuid = getuid();
	playgid = getgid();

	/*
	 * open the score file while the game still has the privileges
	 * it was installed with, and then give them up for good
	 */
	if (strlen(SCOREFILE) < LINLEN)
		strcpy(scorefile, SCOREFILE);
	open_score();

	/* check for print-score option */

	if(argc >= 2 && strcmp(argv[1], "-s") == 0)
	{
		showtop(0);
		exit(0);
	}

	if (argc >= 2 && author() && strcmp(argv[1],"-a") == 0)
	{
		wizard = TRUE;
		argv++;
		argc--;
	}

	/* Check to see if he is a wizard */

	if (argc >= 2 && strcmp(argv[1],"-w") == 0)
	{
		if ((env = getpass(wizstr)) != NULL
		  && (env = crypt(env, "yo")) != NULL
		  && strcmp(PASSWD, env) == 0)
		{
			wizard = TRUE;
			argv++;
			argc--;
		}
	}
	time(&now);
	lowtime = (int) now;

	/* get home and options from environment */

	if ((env = getenv("HOME")) != NULL)
		strncpy(home, env, LINLEN);
	else if ((pw = getpwuid(playuid)) != NULL)
		strncpy(home, pw->pw_dir, LINLEN);
	else
		home[0] = NULL;

	/*
	 * A home directory too long to hold with its slash is taken as
	 * none: cut short, it would name another
	 */
	if (home[LINLEN - 2] != NULL)
		home[0] = NULL;
	else
		strcat(home, "/");
	if (strlen(home) + sizeof ".rogue.save" <= LINLEN)
		strcpy(file_name, home);
	else
		file_name[0] = NULL;	/* no room for the home directory */
	strcat(file_name, ".rogue.save");

	if ((env = getenv("ROGUEOPTS")) != NULL)
		parse_opts(env);

	if (env == NULL || whoami[0] == NULL)
	{
		if((pw = getpwuid(playuid)) == NULL)
		{
			printf("Say, who are you?\n");
			exit(1);
		}
		else
			strucpy(whoami, pw->pw_name, strlen(pw->pw_name));
	}

	if (env == NULL || fruit[0] == NULL)
		strcpy(fruit, "juicy-fruit");

	if (argc == 2)
		if(!restore(argv[1], envp)) /* NOTE: NOW RETURNS */
			exit(1);

	env = getenv("SEED");

	if (env)
		seed = atoi(env);
	else
		seed = 0;

	if (rg_playing())
		;			/* the dungeon of the saved game */
	else if (seed > 0)
		dnum = seed;
	else
		dnum = lowtime + getpid();

	if(wizard || env)
		printf("Hello %s, welcome to dungeon #%d", whoami, dnum);
	else
		printf("Hello %s, One moment while I open the door to the dungeon...",
		   whoami);

	fflush(stdout);
	seed = dnum;
	srand48(seed);			/* init rnd number gen */

	signal(SIGINT, byebye);		/* just in case */
	signal(SIGQUIT ,byebye);

	init_everything();
	initscr();			/* Start up cursor package */

	if (strcmp(ttytype,"dumb") == 0)
	{
		printf("ERROR in terminal parameters.\n");
		printf("Check TERM in environment.\n");
		byebye(1);
	}

	if (LINES < 24 || COLS < 80) {
		printf("ERROR: screen size too small\n");
		byebye(1);
	}
	if (LINES > NUMLINES)		/* the top left of a bigger screen */
		LINES = NUMLINES;
	if (COLS > NUMCOLS)
		COLS = NUMCOLS;

	setup();

	/* Set up windows */

	cw = newwin(0, 0, 0, 0);
	mw = newwin(0, 0, 0, 0);
	hw = newwin(0, 0, 0, 0);
	waswizard = wizard;

	/* Draw current level */

	new_level(NORMLEV);

	/* Start up daemons and fuses */

	daemon(status, TRUE, BEFORE);
	daemon(doctor, TRUE, BEFORE);
	daemon(stomach, TRUE, BEFORE);
	daemon(runners, TRUE, AFTER);
	fuse(swander, TRUE, WANDERTIME);

	/* Give the rogue his weaponry */

	do {
		wpt = pick_one(w_magic);
		switch (wpt)
		{
			case MACE:	case SWORD:	case TWOSWORD:
			case SPEAR:	case TRIDENT:	case SPETUM:
			case BARDICHE:	case PIKE:	case BASWORD:
			case HALBERD:
				alldone = TRUE;
			otherwise:
				alldone = FALSE;
		}
	} while(!alldone);

	item = new_thing(FALSE, WEAPON, wpt);
	obj = OBJPTR(item);
	obj->o_hplus = rnd(3);
	obj->o_dplus = rnd(3);
	obj->o_flags = ISKNOW;
	add_pack(item, TRUE);
	cur_weapon = obj;

	/* Now a bow */

	item = new_thing(FALSE, WEAPON, BOW);
	obj = OBJPTR(item);
	obj->o_hplus = rnd(3);
	obj->o_dplus = rnd(3);
	obj->o_flags = ISKNOW;
	add_pack(item, TRUE);

	/* Now some arrows */

	item = new_thing(FALSE, WEAPON, ARROW);
	obj = OBJPTR(item);
	obj->o_count = 25 + rnd(15);
	obj->o_hplus = rnd(2);
	obj->o_dplus = rnd(2);
	obj->o_flags = ISKNOW;
	add_pack(item, TRUE);

	/* And his suit of armor */

	wpt = pick_one(a_magic);
	item = new_thing(FALSE, ARMOR, wpt);
	obj = OBJPTR(item);
	obj->o_flags = ISKNOW;
	obj->o_ac = armors[wpt].a_class - rnd(4);
	cur_armor = obj;
	add_pack(item, TRUE);
	
	/* Give him some food */

	item = new_thing(FALSE, FOOD, 0);
	add_pack(item, TRUE);

	playit();
}


/*
 * endit:
 *	Exit the program abnormally.
 */
endit()
{
	fatal("Ok, if you want to exit that badly, I'll have to allow it");
}

/*
 * fatal:
 *	Exit the program, printing a message.
 */

fatal(s)
char *s;
{
	clear();
	refresh();
	endwin();
	fprintf(stderr,"%s\n\r",s);
	fflush(stderr);
	byebye(2);
}

/*
 * open_score:
 *	Open the score file, and give up set-id privileges for good
 */
open_score()
{
	reg int i;
	struct stat sbuf, sbuf2;

	while ((i = open("/dev/null", 2)) >= 0 && i < 3)
		continue;
	if (i >= 3)
		close(i);
	if (lstat(scorefile, &sbuf) < 0 || (sbuf.st_mode & S_IFMT) != S_IFREG
	  || sbuf.st_nlink != 1)
		scorefd = -1;
	else if ((scorefd = open(scorefile, O_RDWR|O_NONBLOCK)) >= 0
	  && (fstat(scorefd, &sbuf2) < 0
	  || sbuf2.st_dev != sbuf.st_dev || sbuf2.st_ino != sbuf.st_ino)) {
		close(scorefd);
		scorefd = -1;
	}
	if ((setregid(playgid, playgid) < 0 || setreuid(playuid, playuid) < 0)
	  && (getegid() != playgid || geteuid() != playuid)) {
		perror("srogue");
		exit(1);
	}
}

/*
 * byebye:
 *	Exit here and reset the users terminal parameters
 *	to the way they were when he started
 */

byebye(how)
int how;
{
	if (rg_playing())	/* a file being played back is cut short */
		rg_refuse("Sorry, saved game was not played back.");
	if (!isendwin())
		endwin();

	exit(how);		/* exit like flag says */
}


/*
 * rnd:
 *	Pick a very random number.
 */
rnd(range)
int range;
{
	reg int wh;

	if (range == 0)
		wh = 0;
	else {
		wh = lrand48() % range;
		wh &= 0x7FFFFFFF;
	}
	return wh;
}

/*
 * roll:
 *	roll a number of dice
 */
roll(number, sides)
int number, sides;
{
	reg int dtotal = 0;

	while(number-- > 0)
		dtotal += rnd(sides)+1;
	return dtotal;
}


/*
** setup: 	Setup signal catching functions
*/
setup()
{
	signal(SIGHUP, auto_save);
#ifdef notdef
	signal(SIGINT, auto_save);
#else
	signal(SIGINT, SIG_IGN);
#endif
	signal(SIGQUIT,  byebye);
	signal(SIGILL, game_err);
	signal(SIGTRAP, game_err);
	signal(SIGIOT, game_err);
#ifdef SIGEMT
	signal(SIGEMT, game_err);
#endif
	signal(SIGFPE, game_err);
	signal(SIGBUS, game_err);
	signal(SIGSEGV, game_err);
	signal(SIGSYS, game_err);
	signal(SIGPIPE, auto_save);
	signal(SIGTERM, auto_save);
	sprintf(prbuf, "%d", LINES);
	setenv("LINES", prbuf, 1);
	sprintf(prbuf, "%d", COLS);
	setenv("COLUMNS", prbuf, 1);

	cbreak();
	noecho();
}

/*
** playit:	The main loop of the program.  Loop until the game is over,
**		refreshing things and looking at the proper times.
*/

playit()
{
	reg char *opts;


	/* parse environment declaration of options */

	if (!rg_playing() && (opts = getenv("ROGUEOPTS")) != NULL)
		parse_opts(opts);

	player.t_oldpos = hero;
	oldrp = roomin(&hero);
	nochange = FALSE;
	while (playing)
		command();		/* Command execution */
	endit();
}


/*
** author:	See if a user is an author of the program
*/
author()
{
	switch (playuid) {
		case 0:
			return TRUE;
		default:
			return FALSE;
	}
}
