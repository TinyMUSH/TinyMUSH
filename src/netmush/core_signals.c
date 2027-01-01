/**
 * @file core_signals.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Signal handling for the server loop
 * @ingroup core
 * @version 4.0
 *
 * @copyright Copyright (C) 1989-2027 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#include "config.h"

#include "constants.h"
#include "typedefs.h"
#include "macros.h"
#include "externs.h"
#include "prototypes.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Shared globals from other modules
 *
 */
extern int maxd;
extern FILE *mainlog_fp;

/** @brief Thread of the main loop. Only this one handles signals. */
static pthread_t main_thread;

/** @brief Seconds that the server has to save its data and restart after a crash */
#define CRASH_TIMEOUT 30

/** @brief Files of this process that a server restarted by _bsd_crash_timeout() must not read */
static char crash_pid_file[PATH_MAX];
static char crash_restart_file[PATH_MAX];

/** @brief True if the server must stop after a crash, instead of restarting */
static volatile sig_atomic_t crash_stop = 0;

/** @brief The stack of the handler of a crash, that saves the whole database */
static char crash_stack[1024 * 1024] __attribute__((aligned(16)));

/* Forward declarations for internal functions */
static void _bsd_signal_disable(void);
static inline void _bsd_signal_panic_check(int sig);
static inline void _bsd_signal_log(const char *signame);
static void _bsd_crash_timer(bool stop);

/**
 * @brief Name of a signal that the handler logs. Their numbers depend on the system.
 */
static const char *signal_name(int sig)
{
	switch (sig)
	{
	case SIGILL:
		return "SIGILL";
	case SIGFPE:
		return "SIGFPE";
	case SIGSEGV:
		return "SIGSEGV";
	case SIGTRAP:
		return "SIGTRAP";
	case SIGABRT:
		return "SIGABRT";
#ifdef SIGEMT
	case SIGEMT:
		return "SIGEMT";
#endif
#ifdef SIGBUS
	case SIGBUS:
		return "SIGBUS";
#endif
#ifdef SIGSYS
	case SIGSYS:
		return "SIGSYS";
#endif
	default:
		return "unknown";
	}
}

/**
 * @brief Signal handler function for system signals
 *
 * Processes various system signals and coordinates appropriate server responses.
 * Handles both normal operational signals (SIGHUP, SIGALRM) and critical signals
 * requiring shutdown or restart (SIGTERM, SIGSEGV). Each signal type triggers
 * specific behavior to maintain server stability and reliability.
 *
 * @param sig The signal number that was received.
 *
 * @note Modifies global state through mushstate flags
 * @note Some signals trigger coordinated shutdown or restart
 * @note Called automatically by signal handling system
 * @note Signals can interrupt any code, even malloc(). Except for fatal signals,
 *       this handler only sets flags. The main loop does the work.
 */
static void _bsd_signal_handler(int sig)
{
	int i = 0;
	pid_t child = 0;
	int saved_errno = errno;
	int stat = 0;

	/* The DNS thread keeps the signals of a crash enabled. The main thread must not go on while they are handled. */
	if (!pthread_equal(pthread_self(), main_thread))
	{
		pthread_kill(main_thread, sig);
		errno = saved_errno;
		return;
	}

	switch (sig)
	{
	case SIGUSR1: /* Normal restart soon */
		mushstate.restart_flag = 1;
		break;

	case SIGUSR2: /* Dump a flatfile soon */
		mushstate.flatfile_flag = 1;
		break;

	case SIGALRM: /* Timer */
		mushstate.alarm_triggered = 1;
		break;

	case SIGCHLD: /* Change in child status */
		while ((child = waitpid(0, &stat, WNOHANG)) > 0)
		{
			if (mushconf.fork_dump && mushstate.dumping && child == mushstate.dumper && (WIFEXITED(stat) || WIFSIGNALED(stat)))
			{
				mushstate.dumping = 0;
				mushstate.dumper = 0;
				mushstate.dump_status = stat + 1;
			}
		}

		break;

	case SIGHUP: /* Dump database soon */
		mushstate.dump_signal_flag = 1;
		mushstate.dump_counter = 0;
		break;

	case SIGINT: /* Force a live backup */
		mushstate.backup_flag = 1;
		break;

	case SIGQUIT: /* Normal shutdown soon */
		mushstate.shutdown_flag = 1;
		break;

	case SIGTERM: /* Graceful shutdown with full database dump, soon */
#ifdef SIGXCPU
	case SIGXCPU:
#endif
		mushstate.shutdown_signal = sig;
		mushstate.shutdown_flag = 1;
		break;

	case SIGILL: /* Panic save + restart now, or coredump now */
	case SIGFPE:
	case SIGSEGV:
	case SIGTRAP:
#ifdef SIGEMT
	case SIGEMT:
#endif
#ifdef SIGBUS
	case SIGBUS:
#endif
#ifdef SIGSYS
	case SIGSYS:
#endif
		_bsd_signal_panic_check(sig);
		_bsd_crash_timer(mushconf.sig_action == SA_EXIT);
		__xtree_repair();
		_bsd_signal_log(signal_name(sig));
		bsd_status_report();

		if (mushconf.sig_action != SA_EXIT)
		{
			raw_broadcast(0, "GAME: Fatal signal %s caught, restarting with previous database.", signal_name(sig));
			/* Not good, Don't sync, restart using older db. */
			al_store(); /* Persist any in-memory attribute list before crash dump */
			dump_database_internal(DUMP_DB_CRASH);
			db_sync_attributes();
			dddb_close();

			/* The database was written after this file, which is more complete: the new server must take it */
			char *crash = XASPRINTF("crash", "%s/%s.CRASH", mushconf.bakhome, mushconf.db_file);
			utimensat(AT_FDCWD, crash, NULL, 0);
			XFREE(crash);

			/* Before fork(): on macOS, the child waits forever for the lock of the log, if the signal interrupted a line */
			dump_restart_db();

			/* Try our best to dump a usable core by generating a second signal with the SIG_DFL action. */
			if (fork() > 0)
			{
				_bsd_signal_disable();
				/* In the parent process (easier to follow with gdb), close all our files to avoid corrupting the
				 * child process, then die of the same signal. It is blocked until we return from this handler, so the
				 * core shows where the crash occurred. Without it, a signal sent by another process would let this
				 * process go on with freed memory, and write to the database that the child now uses. */
				for (i = 0; i < maxd; i++)
				{
					close(i);
				}

				alarm(0);
				raise(sig);

				return;
			}

			/* The child only starts the new server */
			execl(mushconf.game_exec, mushconf.game_exec, mushconf.config_file, (char *)NULL);
			_exit(EXIT_FAILURE);
		}
		else
		{
			_bsd_signal_disable();
			log_write_raw(1, "ABORT! net_loop.c, SA_EXIT requested.\n");
			write_status_file(NOTHING, "ABORT! net_loop.c, SA_EXIT requested.");
			abort();
		}

	case SIGABRT: /* Coredump now */
		_bsd_signal_panic_check(sig);
		_bsd_crash_timer(true);
		__xtree_repair();
		_bsd_signal_log(signal_name(sig));
		bsd_status_report();
		_bsd_signal_disable();
		log_write_raw(1, "ABORT! net_loop.c, SIGABRT received.\n");
		write_status_file(NOTHING, "ABORT! net_loop.c, SIGABRT received.");
		abort();
	}

	/* Signal handler is persistent with sigaction(), no need to re-register */
	mushstate.panicking = 0;
	errno = saved_errno;
	return;
}

/**
 * @brief Restart, or stop, a server that hangs while it handles its crash
 *
 * The crash can interrupt malloc(), which then waits forever for its own lock
 * when the handler uses it. This function only makes calls that are safe in a
 * signal handler: the changes since the last write to the database and the
 * connections are lost.
 *
 * @param sig	SIGALRM
 */
static void _bsd_crash_timeout(int sig __attribute__((unused)))
{
	static const char stopping[] = "The server hangs after a crash: it stops.\n";
	static const char restarting[] = "The server hangs after a crash: it restarts without saving.\n";
	int log = mainlog_fp ? fileno(mainlog_fp) : STDERR_FILENO;
	ssize_t written = 0;

	if (crash_stop)
	{
		sigset_t sigs;

		written = write(log, stopping, sizeof(stopping) - 1);
		signal(SIGABRT, SIG_DFL);
		sigemptyset(&sigs);
		sigaddset(&sigs, SIGABRT);
		sigprocmask(SIG_UNBLOCK, &sigs, NULL);
		raise(SIGABRT);
		_exit(EXIT_FAILURE);
	}

	written = write(log, restarting, sizeof(restarting) - 1);
	(void)written;

	/* The new server opens its own socket, and must not find the files of this one */
	for (int i = STDERR_FILENO + 1; i < maxd; i++)
	{
		close(i);
	}

	unlink(crash_restart_file);
	unlink(crash_pid_file);
	execl(mushconf.game_exec, mushconf.game_exec, mushconf.config_file, (char *)NULL);
	_exit(EXIT_FAILURE);
}

/**
 * @brief Give the server CRASH_TIMEOUT seconds to handle its crash
 *
 * @param stop	Stop at the end of this time, instead of restarting
 */
static void _bsd_crash_timer(bool stop)
{
	struct sigaction sa;

	crash_stop = stop;
	alarm(CRASH_TIMEOUT); /* First: it cancels the timer of the game */
	sa.sa_handler = _bsd_crash_timeout;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	sigaction(SIGALRM, &sa, NULL);
}

/**
 * @brief Install and configure signal handlers for the server
 *
 * Sets up comprehensive POSIX signal handling for the TinyMUSH server using sigaction().
 * This function configures the server to respond appropriately to system signals, ensuring
 * proper shutdown, restart, and error handling capabilities.
 */
static void _bsd_signal_setup(void)
{
	sigset_t sigs;
	struct sigaction sa;
	const stack_t crash = {.ss_sp = crash_stack, .ss_size = sizeof(crash_stack), .ss_flags = 0};

	main_thread = pthread_self();
	snprintf(crash_pid_file, sizeof(crash_pid_file), "%s", mushconf.pid_file);
	snprintf(crash_restart_file, sizeof(crash_restart_file), "%s/%s.db.RESTART", mushconf.dbhome, mushconf.mush_shortname);

	/* We have to reset our signal mask, because of the possibility that we triggered a restart on a SIGUSR1.
	 * If we did so, then the signal became blocked, and stays blocked, since control never returns to the
	 * caller; i.e., further attempts to send a SIGUSR1 would fail. */
	sigfillset(&sigs);
	sigprocmask(SIG_UNBLOCK, &sigs, NULL);

	/* Setup sigaction structure for our handler */
	sa.sa_handler = _bsd_signal_handler;
	sigemptyset(&sa.sa_mask);

	/* Restart interrupted syscalls automatically */
	sa.sa_flags = SA_RESTART;

	sigaction(SIGALRM, &sa, NULL);
	sigaction(SIGCHLD, &sa, NULL);
	sigaction(SIGHUP, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGQUIT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	/* Setup for SIG_IGN */
	sa.sa_handler = SIG_IGN;
	sigaction(SIGPIPE, &sa, NULL);
#ifdef SIGXFSZ
	/* A file at the limit of its size: the write fails, as when the disk is full */
	sigaction(SIGXFSZ, &sa, NULL);
#endif

	/* Restore handler for remaining signals */
	sa.sa_handler = _bsd_signal_handler;
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGUSR2, &sa, NULL);
	sigaction(SIGTRAP, &sa, NULL);
#ifdef SIGXCPU
	sigaction(SIGXCPU, &sa, NULL);
#endif

	/* Setup for SIG_IGN */
	sa.sa_handler = SIG_IGN;
	sigaction(SIGFPE, &sa, NULL);

	/* Restore handler for remaining signals. When the stack is full, the handler needs another one to run at all */
	sa.sa_handler = _bsd_signal_handler;
	sa.sa_flags = (sigaltstack(&crash, NULL) == 0) ? SA_RESTART | SA_ONSTACK : SA_RESTART;
	sigaction(SIGILL, &sa, NULL);
	sigaction(SIGSEGV, &sa, NULL);
	sigaction(SIGABRT, &sa, NULL);
#ifdef SIGEMT
	sigaction(SIGEMT, &sa, NULL);
#endif
#ifdef SIGBUS
	sigaction(SIGBUS, &sa, NULL);
#endif
#ifdef SIGSYS
	sigaction(SIGSYS, &sa, NULL);
#endif
}

/**
 * @brief Reset all signal handlers to system default behavior
 *
 * Removes all custom signal handlers installed by the server and restores the default
 * system signal dispositions.
 */
static void _bsd_signal_disable(void)
{
	struct sigaction sa;
	sa.sa_handler = SIG_DFL;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;

	for (int i = 0; i < NSIG; i++)
	{
		sigaction(i, &sa, NULL);
	}
}

/**
 * @brief Check and handle panic state to prevent recursive signal processing
 *
 * Implements panic detection and recovery mechanism to prevent infinite loops
 * in signal handling.
 */
static inline void _bsd_signal_panic_check(int sig)
{
	/* If we are panicking, turn off signal catching and resignal */
	if (mushstate.panicking)
	{
		for (int i = 0; i < NSIG; i++)
		{
			signal(i, SIG_DFL);
		}

		kill(getpid(), sig);
	}

	mushstate.panicking = 1;
}

/**
 * @brief Log a signal reception event to the server log
 *
 * Records the reception of a POSIX signal in the server's problem log for
 * diagnostic and monitoring purposes.
 */
static inline void _bsd_signal_log(const char *signame)
{
	if (mushstate.logging > 0)
	{
		/* The signal interrupted a line of the log. It will not be finished: end it, or this one is refused */
		log_write_raw(0, "\n");
		mushstate.logging = 0;
	}

	log_write(LOG_PROBLEMS, "SIG", "CATCH", "Caught signal %s", signame);
}

/** @brief Choose what each signal does */
void bsd_signal_enable(void)
{
	_bsd_signal_setup();
}

/**
 * @brief Write in the log that a signal came
 *
 * @param signame Its name
 */
void bsd_signal_log(const char *signame)
{
	_bsd_signal_log(signame);
}
