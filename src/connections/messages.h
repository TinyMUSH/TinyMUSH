/**
 * @file messages.h
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief What the game and its connection programs say to each other
 * @version 4.0
 *
 * The game starts one program for each protocol. Two kinds of local connections join them:
 *
 * - The control connection, which the program inherits. When it closes, the program stops.
 *   Its messages have CONTROL_SIZE bytes: a type, then a text, then zeros.
 * - One connection for each player. The program creates it, and gives one end to the game.
 *
 * On the connection of a player, the program sends lines: a type, a text, and a line end.
 *
 * The game sends its text as it is. It never has the byte 0, which starts a message: 0, a type, a
 * text, and a line end. So a text cut anywhere, by a restart for example, never hides what follows.
 *
 * All texts are in UTF-8, or without a known character set when the game is in the legacy mode.
 *
 * @copyright Copyright (C) 1989-2026 TinyMUSH development team.
 *            You may distribute under the terms the Artistic License,
 *            as specified in the COPYING file.
 *
 */

#pragma once

/** Change it with the messages. The game gives it to the program, which stops if it has another one */
#define MESSAGES_VERSION "4"

/* Descriptors that a program inherits */
#define CONTROL_DESCRIPTOR 3
#define LISTENER_DESCRIPTOR 4 /*!< Socket of the port: the game keeps it while a program starts again */

#define CONTROL_SIZE 256

/* Control connection, to the program */
#define CONTROL_CHARSET 'C' /*!< "utf-8" or "legacy". First message: the program accepts nobody before it */

/* Control connection, to the game */
#define CONTROL_OPEN 'O' /*!< "address port" of a new client, with the end of its connection */
#define CONTROL_LOG 'G'	 /*!< Text for the log */

/* Connection of a player, to the game */
#define LINE_TYPED 'L'	 /*!< "received lost text": bytes received and lost since the last one, then a line typed */
#define LINE_CHARSET 'C' /*!< Number of the character set of the client: a CLIENT_CHARSET */
#define LINE_SCREEN 'S'	 /*!< "width height" of the screen of the client, 0 if it does not know one */
#define LINE_TERMINAL 'T' /*!< "colors name": sum of the TERMINAL_ values, and name of the client, in TERMINAL_NAME_CHARACTERS */
#define LINE_LOGIN 'N'	  /*!< Name of the player that this client wants, before LINE_PASSWORD. For a program that has its own login */
#define LINE_PASSWORD 'P' /*!< Its password. The game answers with MESSAGE_LOGIN */
#define LINE_KEY 'K'	  /*!< "0key" to know if this public key in base64 is one of the player, or "1key" to log in: the client has its private key. Also after LINE_LOGIN, with the same answer */
#define LINE_WELCOME 'W'  /*!< This client wants the login screen: such a program does not get it before */
#define LINE_LOG 'G'	 /*!< Text for the log */

/* Connection of a player, to the program */
#define MESSAGE_RECEIVED 'R' /*!< The game has its end of this connection. First message: until then, the program keeps a copy */
#define MESSAGE_CHARSET 'C' /*!< Number of the character set that the player chose */
#define MESSAGE_PROMPT 'P'	/*!< The text before waits for an answer on the same line */
#define MESSAGE_HIDE 'H'	/*!< "1": do not show the next line typed, a password, and send it even if it is empty. "0": show what is typed again */
#define MESSAGE_LOGIN 'A'	/*!< Answer to LINE_PASSWORD or LINE_KEY: "1" or "0" */

/* What a client can do: the values of the Mud Terminal Type Standard (MTTS) */
#define TERMINAL_ANSI 1
#define TERMINAL_256 8
#define TERMINAL_SCREEN_READER 64
#define TERMINAL_TRUECOLOR 256

#define TERMINAL_NAME_SIZE 41 /*!< Room for the name of a client, with its end */

/** Characters of the name of a client. The softcode reads it: nothing that it could evaluate */
#define TERMINAL_NAME_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._/+"
