/**
 * @file net_output.c
 * @author TinyMUSH development team (https://github.com/TinyMUSH)
 * @brief Output to connections: queues, colors and raw messages
 * @ingroup net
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
#include "ansi.h"

#include <stdbool.h>
#include <string.h>

/**
 * @brief Write a message in a buffer of LBUF_SIZE bytes, without filling the rest of it.
 *
 * @param msg Buffer
 * @param format Format, or NULL if the only argument is a text to copy as it is
 * @param ap Arguments of the format
 * @return false if there is no text
 */
static bool format_message(char *msg, const char *format, va_list *ap)
{
	if (format && *format)
	{
		XVSNPRINTF(msg, LBUF_SIZE, format, *ap);
		return true;
	}

	const char *text = va_arg(*ap, char *);

	if (!text)
	{
		return false;
	}

	size_t len = strnlen(text, LBUF_SIZE - 1);

	if (text[len])
	{
		len = utf8_cut(text, len);
	}

	XMEMCPY(msg, text, len);
	msg[len] = '\0';
	return true;
}

/**
 * @brief Write a text in the character set of a client: the same text, or a new one. The caller frees it
 *
 * @param d    Connection
 * @param text Text
 */
static char *text_for_client(DESC *d, char *text)
{
	return (text && d->handler->encode && !(d->flags & DS_CLOSED)) ? d->handler->encode(d, text) : text;
}

/**
 * @brief Send the content of a file to a client, in its character set
 *
 * @param d    Connection
 * @param text Content, released
 */
void queue_file(DESC *d, char *text)
{
	text = text_for_client(d, text);
	queue_write(d, text, (int)strlen(text));
	XFREE(text);
}

/**
 * @brief Raw_notify() without the newline
 *
 * @param player Who does it
 * @param format As printf(), or NULL when the first argument is the text
 */
void raw_notify_html(dbref player, const char *format, ...)
{
	DESC *d;
	char *msg = XTEXT(LBUF_SIZE, "msg");
	va_list ap;
	va_start(ap, format);

	bool found = format_message(msg, format, &ap);
	va_end(ap);

	if (!found)
	{
		XFREE(msg);
		return;
	}

	if (mushstate.inpipe && (player == mushstate.poutobj))
	{
		XSAFELBSTR(msg, mushstate.poutnew, &mushstate.poutbufc);
		XFREE(msg);
		return;
	}

	if (!Connected(player))
	{
		XFREE(msg);
		return;
	}

	if (!Html(player))
	{ /* Don't splooge HTML at a non-HTML player. */
		XFREE(msg);
		return;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		queue_string(d, NULL, msg);
	}
	XFREE(msg);
}

/**
 * @brief Write a message to a player
 *
 * @param player Who does it
 * @param format As printf(), or NULL when the first argument is the text
 */
void raw_notify(dbref player, const char *format, ...)
{
	DESC *d;
	char *msg = XTEXT(LBUF_SIZE, "msg");
	va_list ap;
	va_start(ap, format);

	bool found = format_message(msg, format, &ap);
	va_end(ap);

	if (!found)
	{
		XFREE(msg);
		return;
	}

	if (mushstate.inpipe && (player == mushstate.poutobj))
	{
		XSAFELBSTR(msg, mushstate.poutnew, &mushstate.poutbufc);
		XSAFECRLF(mushstate.poutnew, &mushstate.poutbufc);
		XFREE(msg);
		return;
	}

	if (!Connected(player))
	{
		XFREE(msg);
		return;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		queue_message(d, msg);
		queue_write(d, "\r\n", 2);
	}
	XFREE(msg);
}

/**
 * @brief End a line that raw_notify_html() or another function started
 *
 * @param player Who gets it
 */
void raw_notify_newline(dbref player)
{
	DESC *d;

	if (mushstate.inpipe && (player == mushstate.poutobj))
	{
		XSAFECRLF(mushstate.poutnew, &mushstate.poutbufc);
		return;
	}

	if (!Connected(player))
	{
		return;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		queue_write(d, "\r\n", 2);
	}
}

/**
 * @brief Send message to players who have indicated flags
 *
 * @param inflags  Flag that a player must have, or 0 for all
 * @param template As printf()
 */
void raw_broadcast(int inflags, char *template, ...)
{
	char *buff = XTEXT(LBUF_SIZE, "buff");
	DESC *d;
	int test_flag, which_flag, p_flag;
	va_list ap;

	if (!template || !*template)
	{
		XFREE(buff);
		return;
	}

	va_start(ap, template);
	XVSNPRINTF(buff, LBUF_SIZE, template, ap);
	/*
	 * Note that this use of the flagwords precludes testing for
	 * * type in this function. (Not that this matters, since we
	 * * look at connected descriptors, which must be players.)
	 */
	test_flag = inflags & ~(FLAG_WORD2 | FLAG_WORD3);

	if (inflags & FLAG_WORD2)
	{
		which_flag = 2;
	}
	else if (inflags & FLAG_WORD3)
	{
		which_flag = 3;
	}
	else
	{
		which_flag = 1;
	}

	DESC *dnext;
	for (d = descriptor_list, dnext = ((d != NULL) ? d->next : NULL); d; d = dnext, dnext = ((dnext != NULL) ? dnext->next : NULL))
		if (d->flags & DS_CONNECTED)
		{
			switch (which_flag)
			{
			case 1:
				p_flag = Flags(d->player);
				break;

			case 2:
				p_flag = Flags2(d->player);
				break;

			case 3:
				p_flag = Flags3(d->player);
				break;

			default:
				p_flag = Flags(d->player);
			}

			/*
			 * If inflags is 0, broadcast to everyone
			 */

			if ((p_flag & test_flag) || (!test_flag))
			{
				queue_string(d, NULL, buff);
				queue_write(d, "\r\n", 2);
				bsd_io_output_process(d);
			}
		}
	va_end(ap);
	XFREE(buff);
}

/**
 * @brief Add text to the output queue for the indicated descriptor
 *
 * @param d Connection
 * @param b Text
 * @param n Its length
 */
void queue_write(DESC *d, const char *b, int n)
{
	if (n <= 0 || (d->flags & DS_CLOSED))
	{
		return;
	}

	/* The protocol of the client turns the text into what it reads */
	d->handler->output(d, b, (size_t)n);
}

/**
 * @brief Add data to the output queue, without going through the protocol of the client. session_write() already
 * limits the size of theirs
 *
 * @param d Connection
 * @param b Bytes
 * @param n How many
 */
void queue_raw(DESC *d, const char *b, int n)
{
	int left;
	char *name;
	TBLOCK *tp;

	if (n <= 0 || (d->flags & DS_CLOSED))
	{
		return;
	}

	if (d->handler->terminal && d->output_size + n > mushconf.output_limit)
	{
		bsd_io_output_process(d);
	}

	left = mushconf.output_limit - d->output_size - n;

	if (left < 0 && d->handler->terminal)
	{
		tp = d->output_head;

		if (tp == NULL)
		{
			log_write(LOG_PROBLEMS, "QUE", "WRITE", "Flushing when output_head is null!");
		}
		else
		{
			name = log_getname(d->player);
			log_write(LOG_NET, "NET", "WRITE", "[%d/%s] Output buffer overflow, %d chars discarded by %s", d->descriptor, d->addr, tp->hdr.nchars, name);
			XFREE(name);
			d->output_size -= tp->hdr.nchars;
			d->output_head = tp->hdr.nxt;
			d->output_lost += tp->hdr.nchars;

			if (d->output_head == NULL)
			{
				d->output_tail = NULL;
			}

			XFREE(tp->data);
			XFREE(tp);
		}
	}

	/*
	 * Allocate an output buffer if needed
	 */

	if (d->output_head == NULL)
	{
		tp = (TBLOCK *)XMALLOC(sizeof(TBLOCK), "tp");
		tp->data = XMALLOC(mushconf.output_block_size - sizeof(TBLKHDR), "tp->data");
		tp->hdr.nxt = NULL;
		tp->hdr.start = tp->data;
		tp->hdr.end = tp->data;
		tp->hdr.nchars = 0;
		d->output_head = tp;
		d->output_tail = tp;
	}
	else
	{
		tp = d->output_tail;
	}

	/*
	 * Now tp points to the last buffer in the chain
	 */
	d->output_size += n;
	d->output_tot += n;

	do
	{
		/*
		 * See if there is enough space in the buffer to hold the
		 * * string.  If so, copy it and update the pointers.. All the blocks have
		 * * this size, and it never changes: the copy stays in the block.
		 */
		left = (int)(mushconf.output_block_size - sizeof(TBLKHDR)) - (int)(tp->hdr.end - tp->data);

		if (n <= left)
		{
			memcpy(tp->hdr.end, b, n);
			tp->hdr.end += n;
			tp->hdr.nchars += n;
			n = 0;
		}
		else
		{
			/*
			 * It didn't fit.  Copy what will fit and then
			 * * allocate * another buffer and retry.
			 */
			if (left > 0)
			{
				memcpy(tp->hdr.end, b, left);
				tp->hdr.end += left;
				tp->hdr.nchars += left;
				b += left;
				n -= left;
			}

			tp = (TBLOCK *)XMALLOC(sizeof(TBLOCK), "tp");
			tp->data = XMALLOC(mushconf.output_block_size - sizeof(TBLKHDR), "tp->data");
			tp->hdr.nxt = NULL;
			tp->hdr.start = tp->data;
			tp->hdr.end = tp->data;
			tp->hdr.nchars = 0;
			d->output_tail->hdr.nxt = tp;
			d->output_tail = tp;
		}
	} while (n > 0);
}

/**
 * @brief Callback helper for level_ansi_stream - writes chunks directly to queue
 *
 * @param data    Data
 * @param len     Its length
 * @param context Connection
 */
static void queue_write_callback(const char *data, size_t len, void *context)
{
	DESC *d = (DESC *)context;
	queue_write(d, data, len);
}

typedef struct PostprocessStreamContext
{
	bool apply_nobleed;
	bool apply_colormap;
	ColorType type; /* Colors that the client can show */
	int *cmap;

	char seq_buf[128];
	size_t seq_len;

	char out_buf[8192];
	char *out_ptr;
	char *out_end;
	size_t flush_threshold;

	void (*flush_fn)(const char *data, size_t len, void *ctx);
	void *flush_ctx;
} PostprocessStreamContext;

/**
 * @brief Number of the ANSI code of the color of the text
 *
 * @param state Color
 * @return 30 to 37 or 90 to 97, or -1 if there is none
 */
static inline int postprocess_fg_sgr_from_state(const ColorState *state)
{
	if (!state || state->foreground.is_set != ColorStatusSet)
	{
		return -1;
	}

	int idx = state->foreground.xterm_index; /* A color of the terminal, not one that looks like it */
	if (idx >= 0 && idx < 8)
	{
		return 30 + idx;
	}

	if (idx >= 8 && idx < 16)
	{
		return 90 + (idx - 8);
	}

	return -1;
}

/**
 * @brief Number of the ANSI code of the color of the background
 *
 * @param state Color
 * @return 40 to 47 or 100 to 107, or -1 if there is none
 */
static inline int postprocess_bg_sgr_from_state(const ColorState *state)
{
	if (!state || state->background.is_set != ColorStatusSet)
	{
		return -1;
	}

	int idx = state->background.xterm_index;
	if (idx >= 0 && idx < 8)
	{
		return 40 + idx;
	}

	if (idx >= 8 && idx < 16)
	{
		return 100 + (idx - 8);
	}

	return -1;
}

/**
 * @brief Change one of the 8 basic colors of a state
 *
 * @param state Color to change
 * @param sgr   Number of an ANSI code. Those that are not a basic color do nothing
 */
static inline void postprocess_apply_sgr_to_state(ColorState *state, int sgr)
{
	if (!state)
	{
		return;
	}

	if (sgr >= 30 && sgr <= 37)
	{
		int idx = sgr - 30;
		state->foreground.is_set = ColorStatusSet;
		state->foreground.ansi_index = idx;
		state->foreground.xterm_index = idx;
	}
	else if (sgr >= 40 && sgr <= 47)
	{
		int idx = sgr - 40;
		state->background.is_set = ColorStatusSet;
		state->background.ansi_index = idx;
		state->background.xterm_index = idx;
	}
}

/** @brief Send what the buffer has */
static inline void postprocess_flush(PostprocessStreamContext *ctx)
{
	size_t used = (size_t)(ctx->out_ptr - ctx->out_buf);
	if (used > 0)
	{
		ctx->flush_fn(ctx->out_buf, used, ctx->flush_ctx);
		ctx->out_ptr = ctx->out_buf;
	}
}

/**
 * @brief Add bytes to the buffer, and send it each time that it is full
 *
 * @param ctx  Text being sent
 * @param data Bytes
 * @param len  How many
 */
static inline void postprocess_emit_block(PostprocessStreamContext *ctx, const char *data, size_t len)
{
	while (len > 0)
	{
		size_t space = (size_t)(ctx->out_end - ctx->out_ptr);
		if (space == 0)
		{
			postprocess_flush(ctx);
			space = (size_t)(ctx->out_end - ctx->out_ptr);
		}

		size_t copy_len = (len < space) ? len : space;
		XMEMCPY(ctx->out_ptr, data, copy_len);
		ctx->out_ptr += copy_len;
		data += copy_len;
		len -= copy_len;

		if ((size_t)(ctx->out_ptr - ctx->out_buf) >= ctx->flush_threshold)
		{
			postprocess_flush(ctx);
		}
	}
}

/**
 * @brief Send the escape sequence just read, with the colors that \@colormap changed
 *
 * @param ctx Text being sent
 */
static void postprocess_emit_sequence(PostprocessStreamContext *ctx)
{
	ctx->seq_buf[ctx->seq_len] = '\0';
	const char *seq_ptr = ctx->seq_buf;
	const char *seq_start = seq_ptr;
	ColorState state = ansi_parse_sequence(&seq_ptr);

	if (seq_ptr == seq_start)
	{
		postprocess_emit_block(ctx, ctx->seq_buf, ctx->seq_len);
		ctx->seq_len = 0;
		return;
	}

	ColorState final_state = state;

	if (ctx->apply_nobleed && state.reset == ColorStatusReset && state.foreground.is_set != ColorStatusSet)
	{
		ColorState white_state = {0};
		white_state.foreground.is_set = ColorStatusSet;
		white_state.foreground.ansi_index = 7;
		white_state.foreground.xterm_index = 7;
		white_state.foreground.truecolor = (ColorRGB){255, 255, 255};

		white_state.background = state.background;
		white_state.highlight = state.highlight;
		white_state.underline = state.underline;
		white_state.flash = state.flash;
		white_state.inverse = state.inverse;

		final_state = white_state;
	}

	if (ctx->apply_colormap)
	{
		int n = postprocess_fg_sgr_from_state(&final_state);
		if (n >= C_ANSI_BLACK && n < C_ANSI_NUM && ctx->cmap[n - C_ANSI_BLACK] != 0)
		{
			postprocess_apply_sgr_to_state(&final_state, ctx->cmap[n - C_ANSI_BLACK]);
		}

		n = postprocess_bg_sgr_from_state(&final_state);
		if (n >= C_ANSI_BLACK && n < C_ANSI_NUM && ctx->cmap[n - C_ANSI_BLACK] != 0)
		{
			postprocess_apply_sgr_to_state(&final_state, ctx->cmap[n - C_ANSI_BLACK]);
		}
	}

	char seq_out[128];
	size_t offset = 0;
	ColorStatus status = to_ansi_escape_sequence(seq_out, sizeof(seq_out), &offset, &final_state, ctx->type);
	if (status == ColorStatusNone || offset == 0)
	{
		postprocess_emit_block(ctx, ctx->seq_buf, ctx->seq_len);
	}
	else
	{
		postprocess_emit_block(ctx, seq_out, offset);
	}

	ctx->seq_len = 0;
}

/**
 * @brief Send a part of a text, and change its colors. A sequence can start in a part and end in the next
 *
 * @param data    Text
 * @param len     Its length
 * @param context PostprocessStreamContext
 */
static void postprocess_stream_write(const char *data, size_t len, void *context)
{
	PostprocessStreamContext *ctx = (PostprocessStreamContext *)context;

	for (size_t i = 0; i < len; i++)
	{
		char ch = data[i];

		if (ctx->seq_len > 0 || ch == C_ANSI_ESC)
		{
			if (ctx->seq_len < sizeof(ctx->seq_buf) - 1)
			{
				ctx->seq_buf[ctx->seq_len++] = ch;
			}

			if (ch == 'm')
			{
				postprocess_emit_sequence(ctx);
			}
			else if (ctx->seq_len >= sizeof(ctx->seq_buf) - 1)
			{
				postprocess_emit_block(ctx, ctx->seq_buf, ctx->seq_len);
				ctx->seq_len = 0;
			}

			continue;
		}

		postprocess_emit_block(ctx, &ch, 1);
	}
}

/** @brief End a text: send what is left, even an incomplete sequence */
static void postprocess_stream_finish(PostprocessStreamContext *ctx)
{
	if (ctx->seq_len > 0)
	{
		postprocess_emit_block(ctx, ctx->seq_buf, ctx->seq_len);
		ctx->seq_len = 0;
	}

	postprocess_flush(ctx);
}

/**
 * @brief Send a text to a connection, in the colors and the characters that it accepts
 *
 * @param d      Connection
 * @param format As printf(), or NULL when the first argument is the text
 */
void queue_string(DESC *d, const char *format, ...)
{
	va_list ap;
	char *msg = XTEXT(LBUF_SIZE, "msg");

	va_start(ap, format);

	bool found = format_message(msg, format, &ap);
	va_end(ap);

	if (!found)
	{
		XFREE(msg);
		return;
	}

	remove_link_codes(msg);
	msg = text_for_client(d, msg);

	if (msg)
	{
		if (!mushconf.ansi_colors)
		{
			/* The codes of colors that are already in the text pass as they are */
			level_ansi_stream(msg, false, false, true, queue_write_callback, d);
		}
		else
		{
			bool apply_nobleed = NoBleed(d->player) && (Ansi(d->player) || Color256(d->player) || Color24Bit(d->player));
			bool apply_colormap = (d->colormap != NULL);
			bool needs_postprocessing = apply_nobleed || apply_colormap;

			if (!needs_postprocessing)
			{
				level_ansi_stream(msg, Ansi(d->player), Color256(d->player), Color24Bit(d->player), queue_write_callback, d);
			}
			else
			{
				PostprocessStreamContext ctx = {
					.apply_nobleed = apply_nobleed,
					.apply_colormap = apply_colormap,
					.type = Color24Bit(d->player) ? ColorTypeTrueColor : Color256(d->player) ? ColorTypeXTerm : ColorTypeAnsi,
					.cmap = d->colormap,
					.seq_len = 0,
					.out_ptr = NULL,
					.out_end = NULL,
					.flush_threshold = 0,
					.flush_fn = queue_write_callback,
					.flush_ctx = d};

				ctx.out_ptr = ctx.out_buf;
				ctx.out_end = ctx.out_buf + sizeof(ctx.out_buf);
				ctx.flush_threshold = sizeof(ctx.out_buf) * 80 / 100;

				level_ansi_stream(msg, Ansi(d->player), Color256(d->player), Color24Bit(d->player), postprocess_stream_write, &ctx);
				postprocess_stream_finish(&ctx);
			}
		}
	}

	XFREE(msg);
}

/**
 * @brief Send a text to a connection, without changing its colors
 *
 * @param d      Connection
 * @param format As printf(), or NULL when the first argument is the text
 */
void queue_rawstring(DESC *d, const char *format, ...)
{
	char *msg = XTEXT(LBUF_SIZE, "msg");
	va_list ap;
	va_start(ap, format);

	bool found = format_message(msg, format, &ap);
	va_end(ap);

	if (!found)
	{
		XFREE(msg);
		return;
	}

	msg = text_for_client(d, msg);
	queue_write(d, msg, strlen(msg));
	XFREE(msg);
}

/**
 * @brief Free what a connection has to send and to run
 *
 * @param d Connection
 */
void freeqs(DESC *d)
{
	TBLOCK *tb, *tnext;
	CBLK *cb, *cnext;

	if (!d)
	{
		return;
	}

	tb = d->output_head;

	while (tb)
	{
		tnext = tb->hdr.nxt;
		if (tb->data)
		{
			XFREE(tb->data);
		}
		XFREE(tb);
		tb = tnext;
	}

	d->output_head = NULL;
	d->output_tail = NULL;
	cb = d->input_head;

	while (cb)
	{
		cnext = (CBLK *)cb->hdr.nxt;
		free_command(cb);
		cb = cnext;
	}

	d->input_head = NULL;
	d->input_tail = NULL;

	login_forget(d);
}

/**
 * @brief Remap ANSI colors in output
 *
 * @param player Who does it
 * @param cause  Object that started everything
 * @param key    Switches
 * @param fstr   Color to change
 * @param tstr   Color to show instead
 */
void do_colormap(dbref player, dbref cause, int key, char *fstr, char *tstr)
{
	DESC *d;
	int from_color, to_color, i, x;
	from_color = mushcode_to_sgr((unsigned char)*fstr);
	to_color = mushcode_to_sgr((unsigned char)*tstr);

	if ((from_color < C_ANSI_BLACK) || (from_color >= C_ANSI_NUM))
	{
		notify(player, "That's not a valid color to change.");
		return;
	}

	if ((to_color < C_ANSI_BLACK) || (to_color >= C_ANSI_NUM))
	{
		notify(player, "That's not a valid color to remap to.");
		return;
	}

	for (d = (DESC *)nhashfind((int)player, &mushstate.desc_htab); d; d = d->hashnext)
	{
		if (d->colormap)
		{
			if (from_color == to_color)
			{
				d->colormap[from_color - C_ANSI_BLACK] = 0;
				/*
				 * If no changes, clear colormap
				 */
				x = 0;

				for (i = 0; i < C_ANSI_NUM - C_ANSI_BLACK; i++)
					if (d->colormap[i] != 0)
					{
						x++;
					}

				if (!x)
				{
					XFREE(d->colormap);
					d->colormap = NULL;
					notify(player, "Colors restored to standard.");
				}
				else
				{
					notify(player, "Color restored to standard.");
				}
			}
			else
			{
				d->colormap[from_color - C_ANSI_BLACK] = to_color;
				notify(player, "Color remapped.");
			}
		}
		else
		{
			if (from_color == to_color)
			{
				notify(player, "No color change.");
			}
			else
			{
				d->colormap = (int *)XCALLOC(C_ANSI_NUM - C_ANSI_BLACK, sizeof(int), "d->colormap");
				d->colormap[from_color - C_ANSI_BLACK] = to_color;
				notify(player, "Color remapped.");
			}
		}
	}
}
