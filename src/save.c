/* EMACS_MODES: !fill,tabstop=4,c */
/*
 * save and restore routines
 *
 * @(#)save.c	9.0	(rdk)	 7/17/84
 */

#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include "rogue.h"
#include "rogue.ext"

#ifdef BSD
#define srand48(seed)	srandom(seed)
#endif

EXTCHAR *sys_errlist[], version[], encstr[];
EXTCHAR *ctime();
EXTINT errno;

typedef struct stat STAT;
STAT sbuf;

/*
 * ignore:
 *	Ignore ALL signals possible
 */
ignore()
{
	int i;

	for (i = 0; i < NSIG; i++)
		signal(i, SIG_IGN);
}

/*
 * save_it:
 *	Ask where to save the current game, and save it
 */
save_it()
{
	reg FILE *savef;
	reg int c;
	char buf[LINLEN];

	mpos = 0;
	if (file_name[0] != NULL) {
		msg("Save file (%s)? ", file_name);
		do {
			c = readchar();
			if(c == ESCAPE) {
				msg("");
				return FALSE;
			}
		} while (c != 'n' && c != 'y');
		mpos = 0;
		if (c == 'y')
			goto gotfile;
	}
	msg("File name: ");
	mpos = 0;
	buf[0] = NULL;
	if (get_str(buf, cw) == QUIT) {
		msg("");
		return FALSE;
	}
	if (buf[0] == '~' && strlen(home) + strlen(buf) < LINLEN) {
		strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
		strcpy(buf, home);		/* a file in the home directory */
		strcat(buf, prbuf);
	}
	strcpy(file_name, buf);
gotfile:
	c = dosave();		/* try to save this game */
	if (c == FALSE) {
		setup();		/* catch the signals again */
		msg("Could not save game to file %s", file_name);
	}
	return c;
}

/*
 * auto_save:
 *	End the game on a hangup, a terminate or a broken pipe.
 *	Only an S saves the game.
 */
auto_save()
{
	ignore();
	if (rg_playing())	/* a file being played back is cut short */
		rg_refuse("Sorry, saved game was not played back.");
	file_name[0] = NULL;	/* only an S saves the game */
	dosave();		/* save this game */
	byebye(1);		/* so long for now */
}

/*
 * game_err:
 *	When an error occurs. Set error flag and save game.
 */
game_err()
{
	int ok;

	ignore();
	if (rg_playing())	/* a file being played back is cut short */
		rg_refuse("Sorry, saved game was not played back.");
	file_name[0] = NULL;	/* only an S saves the game */
	ok = dosave();			/* try to save this game */
	clear();
	refresh();
	endwin();

	printf("\nInternal error !!!\n\nYour game was ");
	if (ok)
		printf("saved.");
	else
		printf("NOT saveable.");

	printf("\n\nTo assist in solving this error, do this:\n\n");
	printf("\tmv core YOUR_ID.core\n");
	printf("\tuucp ihnp4!akgua!bcs3b2!rdk!YOUR_ID.core YOUR_ID.core\n");
	fflush(stdout);

	signal(SIGIOT, SIG_DFL);	/* allow core dump signal */
	abort();			/* cause core dump */
	byebye(3);
}

/*
 * dosave:
 *	Set UID back to user and save the game
 */
dosave()
{
	FILE *savef;
	int fd;

	ignore();
	setuid(playuid);
	setgid(playgid);
	umask(022);

	if (file_name[0] != NULL) {
		if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
			unlink(file_name);
		if ((fd = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400)) >= 0
		  && (savef = fdopen(fd, "w")) != NULL)
		{
			if (save_file(savef))
				return TRUE;
			unlink(file_name);
		}
	}
	return FALSE;
}

/*
 * save_file:
 *	Do the actual save of this game to a file
 */
save_file(savef)
FILE *savef;
{
	reg int fnum, ok;

#ifdef notdef
	/*
	 * force allocation of the buffer now so that inodes, etc
	 * can be checked when restoring saved games.
	 */
	fnum = fileno(savef);
	fstat(fnum, &sbuf);
	write(fnum, "RDK", 4);
	lseek(fnum, 0L, 0);
	write(fnum, version, (unsigned int) (sbrk(0) - version));
	close(fnum);
#else
	ok = rg_save(savef);
	if (fclose(savef) != 0)
		ok = FALSE;
#endif
	signal(SIGINT, byebye);
	signal(SIGQUIT, byebye);
	if (ok) {
		wclear(cw);
		draw(cw);
	}
	return ok;
}

/*
 * restore:
 *	Restore a saved game from a file
 */
restore(file, envp)
char *file, **envp;
{
	register inf, pid;
	int ret_status;
	extern char **environ;
	char buf[LINLEN];
	STAT sbuf2;

	if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0 || fstat(inf, &sbuf2) < 0) {
		printf("Cannot read save game %s\n",file);
		return FALSE;
	}

	fflush(stdout);
	if (encread(buf, strlen(version) + 1, inf) != strlen(version) + 1
	  || strcmp(buf, version) != 0) {
		printf("Sorry, saved game version is out of date.\n");
		return FALSE;
	}

	fflush(stdout);
	lseek(inf, 0L, 0);
	if (!rg_load(inf, (long) sbuf2.st_size))
		return FALSE;
#ifdef notdef
	brk(version + sbuf2.st_size);
	read(inf, version, (unsigned int) sbuf2.st_size);

	/*
	 * we do not close the file so that we will have a hold of the
	 * inode for as long as possible
	 */
	if (!wizard)
	{
		if(sbuf2.st_ino!=sbuf.st_ino) {
			printf("Sorry, saved game is not in the same file.\n");
			return FALSE;
		}
	}

	mpos = 0;
	mvwprintw(cw, 0, 0, "%s: %s", file, ctime(&sbuf2.st_mtime));
#endif

	/* defeat multiple restarting from the same place */

	if (!wizard && !rg_checking())
	{
		if (sbuf2.st_nlink != 1 || (lstat(file, &sbuf) >= 0
		  && (sbuf.st_mode & S_IFMT) == S_IFLNK))
		{
			printf("Cannot restore from a linked file\n");
			return FALSE;
		}
#ifdef notdef
		else
		{
			if ((pid = fork()) < 0) {
				endwin();
				printf("Cannot unlink file\n");
				return FALSE;
			}

			/* set id to unlink file */
			if(pid == 0)
			{
				setuid(playuid);
				setgid(playgid);
				unlink(file);
				exit(0);
			}
			/* wait for unlink to finish */
			else
			{
				while(wait(&ret_status) != pid && errno != ECHILD)
					continue;
				if (ret_status < 0)
				{
					printf("Cannot unlink file\n");
					return FALSE;
				}
			}
		}
#endif
	}
	environ = envp;
/*
	if (!My_term && isatty(2)) {
		struct screen *sp;
		struct screen *set_term();
		char *sp;

		gettmode();

		if ((sp = getenv("TERM")) == NULL)
			sp = Def_term;

		setterm(sp);
		setterm("q1");
		_tty_ch = 2;

		sp = newterm(getenv("TERM"), stdout);
		set_term(sp);
	}
	else
		setterm(Def_term);
*/

	if (strlen(file) < LINLEN)
		strcpy(file_name, file);
#ifdef notdef
	setup();
	restscr(cw);
	srand48(getpid());
	playit();
#endif
	return rg_play(file, inf, sbuf2.st_mtime);
}

/*
 * encwrite:
 *	Perform an encrypted write
 */
encwrite(start, size, outf)
reg char *start;
unsigned int size;
reg FILE *outf;
{
	reg char *ep;

	ep = encstr;

	while (size--) {
		putc(*start++ ^ *ep++, outf);
		if (*ep == '\0')
			ep = encstr;
	}
}

/*
 * encread:
 *	Perform an encrypted read
 */
encread(start, size, inf)
reg char *start;
unsigned int size;
reg int inf;
{
	reg char *ep, *buff;
	reg int rdsiz;
	reg unsigned int siz;

	buff = start;
	for (siz = size; siz > 0;) {
		rdsiz = read(inf, buff, (siz > 16384 ? 16384 : siz));
		if (rdsiz == -1)
			return rdsiz;
		if (rdsiz == 0)		/* the file ends early */
			break;
		siz -= rdsiz;
		buff += rdsiz;
	}

	ep = encstr;
	size -= siz;
	siz = size;
	while (siz--) {
		*start++ ^= *ep++;
		if (*ep == '\0')
			ep = encstr;
	}
	return size;
}
