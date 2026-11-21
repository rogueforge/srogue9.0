/* EMACS_MODES: !fill,tabstop=4 */
/*
 * This file has all the code for the option command.
 *
 * @(#)options.c	9.0	(rdk)	 7/17/84
 *
 */

#include <ctype.h>
#include "rogue.h"
#include "rogue.ext"

/*
 * description of an option and what to do with it
 */
struct optstruct {
	char	*o_name;	/* option name */
	char	*o_prompt;	/* prompt for interactive entry */
	char	*o_opt;		/* pointer to thing to set */
};

typedef struct optstruct	OPTION;

int	put_str(), get_str();

OPTION	optlist[] = {
	{ "name",	"Name: ",		whoami },
	{ "fruit",	"Fruit: ",		fruit },
	{ "file", 	"Save file: ",	file_name }
};
#define	NUM_OPTS	(sizeof optlist / sizeof (OPTION))

/*
 * print and then set options from the terminal
 */
option()
{
	reg OPTION	*op;
	reg int	wh;

	wclear(hw);
	touchwin(hw);
	/*
	 * Display current values of options
	 */
	for (op = optlist; op < &optlist[NUM_OPTS]; op++) {
		wh = op - optlist;
		mvwaddstr(hw, wh, 0, op->o_prompt);
		mvwaddstr(hw, wh, 16, op->o_opt);
	}
	/*
	 * Set values
	 */
	wmove(hw, 0, 0);
	for (op = optlist; op < &optlist[NUM_OPTS]; op++) {
		wmove(hw, op - optlist, 16);
		if ((wh = get_str(op->o_opt, hw))) {
			if (wh == QUIT)
				break;
			else if (op > optlist) {
				wmove(hw, op - optlist, 16);
				op -= 2;
			}
			else {
				putchar(7);
				wmove(hw, 0, 0);
				op -= 1;
			}
		}
	}
	/*
	 * Switch back to original screen
	 */
	dbotline(hw,spacemsg);
	restscr(cw);
	after = FALSE;
}


/*
 * get_str:
 *	Set a string option
 */
#define CTRLB	2
get_str(opt, awin)
char *opt;
WINDOW *awin;
{
	reg char *sp;
	reg int c, oy, ox;
	char buf[LINLEN];

	draw(awin);
	getyx(awin, oy, ox);
	/*
	 * loop reading in the string, and put it in a temporary buffer
	 */
	for (sp = buf; (c=readchar()) != '\n' && c != '\r' && c != ESCAPE;
	  wclrtoeol(awin), draw(awin)) {
		if (( (int)sp - (int)buf ) >= 50) {
			*sp = NULL;			/* line was too long */
			strucpy(opt,buf,strlen(buf));
			mvwaddstr(awin, 0, 0, "Name was truncated --More--");
			wclrtoeol(awin);
			draw(awin);
			wait_for(' ');
			mvwprintw(awin, 0, 0, "Called: %s",opt);
			draw(awin);
			return NORM;
		}
		if (c == -1)
			continue;
		else if(c == erasechar() || c == '\b' || c == 0177) {	/* erase */
			if (sp > buf) {
				reg int i;
	
				sp--;
				for (i = strlen(unctrl(*sp)); i; i--)
					waddch(awin, '\b');
			}
			continue;
		}
		else if (c == killchar() || c == CTRL('U')) {   /* kill the line */
			sp = buf;
			wmove(awin, oy, ox);
			continue;
		}
		else if (sp == buf) {
			if (c == CTRLB)			/* CTRL - B */
				break;
		}
		*sp++ = c;
		waddstr(awin, unctrl(c));
	}
	*sp = NULL;
	if (sp > buf)	/* only change option if something was typed */
		if (opt == file_name && buf[0] == '~'
		  && strlen(home) + strlen(buf) < LINLEN) {
			strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
			strcpy(opt, home);		/* a file in the home directory */
			strcat(opt, prbuf);
		}
		else
			strucpy(opt, buf, strlen(buf));
	wmove(awin, oy, ox);
	waddstr(awin, opt);
	waddstr(awin, "\n\r");
	draw(awin);
	if (awin == cw)
		mpos += sp - buf;
	if (c == CTRLB)
		return MINUS;
	if (c == ESCAPE)
		return QUIT;
	return NORM;
}

/*
 * parse_opts:
 *	Parse options from string, usually taken from the environment.
 *	the string is a series of comma seperated values, with strings
 *	being "name=....", with the string being defined up to a comma
 *	or the end of the entire option string.
 */

parse_opts(str)
char *str;
{
	reg char *sp;
	reg OPTION *op;
	reg int len;

	while (*str) {
		for (sp = str; isalpha((unsigned char) *sp); sp++)	/* get option name */
			continue;
		len = sp - str;
		for (op = optlist; op < &optlist[NUM_OPTS]; op++) {
			if (len > 0 && EQSTR(str, op->o_name, len)) {
				reg char *start;
				char value[LINLEN];
	
				for (str = sp; *str == '='; str++)
					continue;
				for (sp = str; *sp && *sp != ','; sp++)
					continue;
				start = (char *) op->o_opt;
				strucpy(value, str, sp - str);
				/*
				 * A ~ is the home directory where the two fit together
				 */
				if (*str == '~') {
					char rest[LINLEN];

					for (str++; str < sp && *str == '/'; str++)
						continue;
					strucpy(rest, str, sp - str);
					if (rest[0] == '\0')
						value[0] = '\0';
					else if (strlen(home) + strlen(rest) < LINLEN) {
						strcpy(value, home);
						strcat(value, rest);
					}
				}
				if (value[0] != '\0')
					strcpy(start, value);
			}
		}
		/*
		 * skip to start of next option name
		 */
		while (*sp && !isalpha((unsigned char) *sp))
			sp++;
		str = sp;
	}
}

/*
 * copy string using unctrl for things, but no more of it than a
 * string of LINLEN holds
 */
strucpy(s1, s2, len)
char *s1, *s2;
int len;
{
	reg char *sp, *end = s1 + LINLEN - 1;

	while (len-- > 0) {
		sp = unctrl(*s2++);
		if (s1 + strlen(sp) > end)
			break;
		strcpy(s1, sp);
		s1 += strlen(sp);
	}
	*s1 = NULL;
}
