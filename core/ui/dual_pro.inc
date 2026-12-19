// SPDX-License-Identifier: MIT
// Modern Pro dual watch. Included by ui_screens.c inside CONFIG_DUAL_WATCH.
// Use a small fixed palette on the indexed display. Draw the background muted
// during a call instead of allocating a second frame buffer for the overlay.
#define PRO_BG RGB565(2, 9, 22)
#define PRO_PANEL RGB565(7, 23, 45)
#define PRO_BAR RGB565(15, 40, 71)
#define PRO_LINE RGB565(56, 83, 117)
#define PRO_BLUE RGB565(16, 155, 255)
#define PRO_TEXT RGB565(248, 252, 255)
#define PRO_SOFT RGB565(164, 186, 208)
#define PRO_RX RGB565(66, 245, 161)
#define PRO_TX RGB565(255, 106, 111)

static void pro_box(int x, int y, int w, int h, int r, color_t edge, color_t inside)
{
	for (int i = 0; i < h; i++) {
		int n = i < h - 1 - i ? i : h - 1 - i;
		int inset = n < r ? r - n : 0;
		int width = w - 2 * inset;
		gfx_hline(x + inset, y + i, width, edge);
		if (n)
			gfx_hline(x + inset + 1, y + i, width - 2, inside);
	}
}

// Fit the complete string before resorting to the normal text shortening rule.
static void pro_text(const font_t *f, int x, int y, int w, int h, const char *s, int align, color_t c)
{
	if (w <= 0 || !s || !*s)
		return;
	const font_t *sizes[] = { ui_layout.medium, ui_layout.small, ui_layout.tiny, &font_aa_6x12, &font_5x8 };
	for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0] && gfx_text_width(f, s) > w; i++)
		if (sizes[i]->h <= h && sizes[i]->w < f->w)
			f = sizes[i];
#ifdef DM36_UI_LOW_STACK
	// Classic's row scratch is idle while the UI task draws Pro or a card.
	_Static_assert(sizeof dual_r3 >= 64, "dual text scratch");
	char *fit = dual_r3;
#else
	char fit[64];
#endif
	gfx_text_fit(f, s, w, fit, 64);
	int extra = w - gfx_text_width(f, fit);
	gfx_text(f, x + (align < 0 ? 0 : align ? extra : extra / 2), y + (h - f->h) / 2, fit, c);
}

static void pro_meter(int x, int y, int w, int h, int dbm, color_t c)
{
	int n = dbm < 0 ? (dbm + 130) / 6 : 0;
	for (int i = 0; i < 10; i++)
		gfx_fill(x + i * w / 10, y, w / 10 - 1, h, i < n ? c : PRO_LINE);
}

static void pro_freq(char *out, size_t len, const char *prefix, uint32_t hz)
{
	sbuf_t b;
	sb_init(&b, out, len);
	sb_str(&b, prefix);
	if (!hz) {
		sb_str(&b, "--");
		return;
	}
	sb_u32(&b, hz / 1000000u, 1);
	sb_chr(&b, '.');
	sb_u32(&b, hz / 100u % 10000u, 4);
	if (hz % 100u)
		sb_u32(&b, hz % 100u, 2);
}

static void pro_strip(const radio_view_t *v, const ui_state_t *s, int h)
{
	int w = gfx_width();
	const font_t *f = h >= 18 ? &font_aa_8x16 : &font_5x8;
	if (s->locked || s->unread || s->no_battery || s->battery_pct <= 15 || v->state == RS_TX) {
		ui_draw_top(v, s, NULL, NULL);
		return;
	}
	gfx_fill(0, 0, w, h - 1, PRO_PANEL);
	char buf[16];
	sbuf_t b;
	sb_init(&b, buf, sizeof buf);
	ui_position_t pos;
	if (s->gps >= UI_GPS_SEARCH && ui_svc_position(&pos) && pos.utc_hms != 0xffffffffu) {
		uint32_t mins = pos.utc_hms / 10000u * 60u + pos.utc_hms / 100u % 100u;
		bool utc = true;
#if CONFIG_W2_STYLES
		uint8_t opts = ui_svc_w2_style_extras();
		utc = (opts & 8u) != 0;
		if (!utc)
			mins = clock_local_minutes(pos.date, pos.utc_hms, s->w2_utc_off,
				(opts & 16u) ? CLOCK_DST_US : (opts & 32u) ? CLOCK_DST_EU : CLOCK_DST_NONE);
#endif
		sb_u32(&b, mins / 60u % 24u, 2);
		sb_chr(&b, ':');
		sb_u32(&b, mins % 60u, 2);
		if (utc)
			sb_chr(&b, 'Z');
	} else {
		sb_str(&b, "DUAL");
	}
	pro_text(f, 4, 0, 6 * f->w, h, buf, -1, PRO_TEXT);
	pro_text(f, 0, 0, w, h, "MM COMTECH", 0, PRO_TEXT);
	sb_init(&b, buf, sizeof buf);
	sb_u32(&b, s->battery_pct, 1);
	sb_chr(&b, '%');
	int x = w - 3 - gfx_text_width(f, buf);
	pro_text(f, x, 0, w - x, h, buf, -1, PRO_TEXT);
	int bw = 2 * f->w, bh = f->h / 2 + 1;
	x -= bw + 4;
	gfx_icon_battery(x, (h - bh) / 2, bw, bh, s->battery_pct, PRO_TEXT, PRO_TEXT);
#if CONFIG_GPS
	if (s->gps != UI_GPS_NONE && h >= 18) {
		const gps_glyph_t *g = gps_glyph(bh);
		gps_icon(x - g->w - 3, (h - g->h) / 2, g, s->gps, PRO_TEXT);
	}
#endif
}

static void pro_pane(const ui_state_t *s, int i, int y, int h, bool dim, bool tx)
{
	const ui_dual_pane_t *p = &s->dual.pane[i];
	int w = gfx_width();
	bool big = gfx_height() >= 280, sel = s->dual.sel == i;
	int margin = big ? 6 : 2, x = big ? 12 : 6, end = w - x;
	const font_t *f = big ? ui_layout.small : &font_5x8;
	int row = big ? 20 : 8;
	int title = big ? row : h >= 36 ? 12 : row;
	const font_t *label = !big && title == 12 ? &font_aa_6x12 : f;
	color_t ink = dim ? PRO_LINE : PRO_TEXT, blue = dim ? PRO_LINE : PRO_BLUE;
	color_t accent = dim ? PRO_LINE : tx ? PRO_TX : p->rx ? PRO_RX : sel ? PRO_BLUE : PRO_LINE;
	pro_box(margin, y, w - 2 * margin, h, big ? 6 : 3, accent, PRO_PANEL);
	int top = y + (big ? 4 : 2);
	int tag = big ? 24 : 10;
	gfx_fill(x, top, tag, title, blue);
	pro_text(label, x, top, tag, title, i ? "B" : "A", 0, PRO_BG);
	const char *state = tx ? "TX" : p->rx ? "RX" : p->busy ? "BUSY" : sel ? "PTT" : "";
	char buf[48];
	dual_name(s, i, buf, sizeof buf);
	if (big) {
		int mx = x + tag + 6;
		gfx_fill(mx, top, 49, row, blue);
		pro_text(f, mx, top, 49, row, dual_mode_word(p), 0, PRO_BG);
		pro_text(f, mx + 56, top, end - mx - 94, row, ui_power_name(p->power, p->tx_hz), -1, ink);
		pro_text(f, end - 36, top, 36, row, state, 1, tx || p->rx ? accent : ink);
		pro_text(ui_layout.large, x, top + row, end - x, h - 66, buf, -1, ink);
	} else {
		pro_text(label, x + tag + 3, top, 28, title, dual_mode_word(p), -1, blue);
		pro_text(label, x + tag + 32, top, end - x - tag - 55, title, buf, -1, ink);
		pro_text(label, end - 22, top, 22, title, state, 1, ink);
	}
	int freq_h = big ? row : h >= 38 ? 12 : row;
	const font_t *freq = !big && freq_h == 12 ? &font_aa_6x12 : f;
	int fy = big ? y + h - 42 : top + title + (h - 4 - title - freq_h - row) / 2;
	int half = (end - x) / 2;
	pro_freq(buf, sizeof buf, "RX ", p->rx_hz);
	pro_text(freq, x, fy, half - 1, freq_h, buf, -1, ink);
	pro_freq(buf, sizeof buf, "TX ", p->tx_hz);
	pro_text(freq, x + half, fy, half, freq_h, buf, 1, dim ? PRO_LINE : PRO_TX);
	sbuf_t b;
	sb_init(&b, buf, sizeof buf);
	sb_str(&b, p->detail);
	if (p->target[0]) {
		sb_chr(&b, ' ');
		sb_str(&b, p->target);
	}
	int dy = y + h - row - 2, mw = big ? 78 : 40;
	pro_text(f, x, dy, end - x - mw - 3, row, buf, -1, dim ? PRO_LINE : PRO_SOFT);
	pro_meter(end - mw, dy + row / 4, mw, row / 2, p->rx ? p->rssi_dbm : 0, dim ? PRO_LINE : PRO_RX);
}

static void pro_history(const ui_state_t *s, int y, int bottom, bool dim)
{
	int w = gfx_width(), left = 6;
	bool big = bottom - y >= 70;
	const font_t *f = big ? &font_aa_8x16 : &font_5x8;
	color_t ink = dim ? PRO_LINE : PRO_TEXT;
	if (big) {
		gfx_fill(left, y, w - 2 * left, 18, PRO_BAR);
		pro_text(f, 12, y, w - 24, 18, "LAST HEARD", -1, ink);
		y += 18;
	}
	const ui_dual_t *d = &s->dual;
	int row = (bottom - y) / 3;
	if (row < 8)
		return;
	if (!d->calls)
		pro_text(f, left, y, w - left * 2, row, TR(EMPTY_NO_CALLS_HEARD, "No calls heard yet"), 0, PRO_SOFT);
	for (int i = 0; i < d->calls && i < 3; i++, y += row) {
		int tw = big ? 16 : 9;
		gfx_fill(left, y, w - left * 2, row, PRO_PANEL);
		if (row > f->h)
			gfx_hline(left, y + row - 1, w - left * 2, PRO_LINE);
		gfx_fill(left + 2, y + (row - f->h) / 2, tw, f->h, dim ? PRO_LINE : PRO_BLUE);
		pro_text(f, left + 2, y, tw, row, d->hist[i].pane ? "B" : "A", 0, PRO_BG);
		int x = left + tw + 7, end = w - left - 3;
		char age[16];
		sbuf_t b;
		sb_init(&b, age, sizeof age);
		sb_age_long(&b, s->now_ms - d->hist[i].ms);
		const char *name = d->hist[i].caller;
		int aw = gfx_text_width(f, age);
		if (gfx_text_width(f, name) + aw + 2 * f->w <= end - x) {
			pro_text(f, end - aw, y, aw, row, age, 1, dim ? PRO_LINE : PRO_SOFT);
			end -= aw + f->w;
		}
		pro_text(f, x, y, end - x, row, name, -1, ink);
	}
}

static void pro_pair(int x, int y, int width, int h, const char *label, const char *value, color_t fg)
{
	const font_t *f = h >= 16 ? &font_aa_8x16 : &font_5x8;
	int offset = gfx_text_width(f, label) + f->w;
	pro_text(f, x, y, offset, h, label, -1, fg);
	pro_text(f, x + offset, y, width - offset, h, value, 1, fg);
}

static void __attribute__((noinline)) pro_card(const radio_view_t *v, const ui_state_t *s, bool tx)
{
	const ui_dual_t *d = &s->dual;
	unsigned pane = tx ? d->sel : d->source_pane;
	const ui_dual_pane_t *p = &d->pane[pane];
	int w = gfx_width(), h = gfx_height();
	bool big = h >= 280, mono = gfx_bpp() == 1;
	int pad = big ? 12 : mono ? 1 : 5, x = pad + (big ? 11 : 4), width = w - 2 * x;
	int height = big ? 218 : mono ? 62 : 106, y = (h - height) / 2;
#if CONFIG_VOLUME_BAR
	if (!mono && s->volbar >= 0) {
		int bottom = RFOUNDRY_VOLUME_B && s->volbar_b >= 0 ? ui_volume_bars_y() : ui_layout.hint_y;
		if (y + height > bottom)
			y = bottom - height;
		if (y < 0)
			y = 0;
	}
#endif
	color_t accent = mono ? 1 : tx ? PRO_TX : d->live ? PRO_RX : PRO_BLUE;
	color_t ink = mono ? 1 : PRO_TEXT, paper = mono ? 0 : PRO_BG;
#ifdef GFX_FIT_TRACE
	gfx_trace_overlay(pad, y, w - 2 * pad, height);
#endif
	pro_box(pad, y, w - 2 * pad, height, big ? 7 : 2, accent, mono ? 0 : PRO_PANEL);
	int head = big ? 25 : mono ? 9 : 13;
	gfx_fill(pad + 2, y + 2, w - 2 * pad - 4, head, accent);
	const font_t *f = big ? &font_aa_8x16 : &font_5x8;
	pro_text(big ? ui_layout.medium : f, x, y + 2, width - (big ? 55 : 32), head,
		 tx ? "TRANSMITTING" : d->live ? "RECEIVING" : "LAST CALL", -1, paper);
	pro_text(f, w - x - 5 * f->w, y + 2, 5 * f->w, head, pane ? "VFO B" : "VFO A", 1, paper);
	y += head + 3;
	char value[48];
#ifdef DM36_UI_LOW_STACK
	// The name and its substring are drawn before the first detail row.
	char *name = value;
#else
	char name[48];
#endif
	bool more;
	gfx_text_alt(tx ? p->name : p->caller, 0, name, sizeof value, &more);
	char *first = !tx && d->src ? strchr(name, ' ') : NULL;
	if (first)
		*first++ = 0;
	if (!name[0])
		str_copy(name, sizeof value, dual_mode_word(p));
	int title = big ? 40 : mono ? 9 : 18;
	pro_text(big ? ui_layout.large : mono ? f : &font_aa_8x16, x, y, width, title, name, 0, ink);
	y += title;
	int sub = big ? 24 : mono ? 8 : 12;
	pro_text(big ? ui_layout.medium : mono ? f : &font_aa_6x12, x, y, width, sub,
		 first && *first ? first : tx ? p->target : p->name, 0, accent);
	y += sub;
	if (!mono) {
		int loc = big ? 20 : 9;
		pro_text(f, x, y, width, loc, tx ? dual_mode_word(p) : d->extra, 0, PRO_SOFT);
		y += loc;
		gfx_hline(x, y, width, PRO_LINE);
		y += big ? 3 : 1;
	}
	int row = big ? 20 : mono ? 8 : 9;
	sbuf_t b;
	sb_init(&b, value, sizeof value);
	if (!tx && d->src) {
		sb_u32(&b, d->src, 1);
		pro_pair(x, y, width, row, "DMR ID", value, ink);
	} else {
		pro_freq(value, sizeof value, "", tx ? p->tx_hz : p->rx_hz);
		pro_pair(x, y, width, row, tx ? "TX MHz" : "RX MHz", value, ink);
	}
	y += row;
	if (!tx && d->dst) {
		sb_init(&b, value, sizeof value);
		sb_u32(&b, d->dst, 1);
		if (p->target[0] && !strncmp(p->target, "TG ", 3)) {
			size_t n = strlen(value);
			if (!strncmp(p->target + 3, value, n) && p->target[3 + n] == ' ')
				sb_str(&b, p->target + 3 + n);
		}
		pro_pair(x, y, width, row, d->group ? "Talkgroup" : "Private", value, ink);
	} else {
		pro_pair(x, y, width, row, "Mode", dual_mode_word(p), ink);
	}
	y += row;
	if (!mono) {
		pro_pair(x, y, width, row, p->mode == RADIO_MODE_DMR ? "Slot / Color" : "Channel", p->detail, ink);
		y += row;
	}
	if (!tx && d->signal < 0 && d->signal != INT16_MIN) {
		sb_init(&b, value, sizeof value);
		sb_i32(&b, d->signal);
		sb_str(&b, " dBm");
		int mw = width - 9 * f->w;
		pro_meter(x, y + row / 4, mw, row / 2, d->signal, accent);
		pro_text(f, x + mw, y, width - mw, row, value, 1, ink);
	} else
		pro_pair(x, y, width, row, tx ? "Power" : "Signal", tx ? ui_power_name(v->power, p->tx_hz) : "--", ink);
	y += row;
	sb_init(&b, value, sizeof value);
	sb_mmss(&b, tx ? v->tx_elapsed_ms / 1000u : d->seconds);
	pro_pair(x, y, width, row, "Call duration", value, ink);
}

static bool pro_home(const radio_view_t *v, const ui_state_t *s)
{
	const ui_dual_t *d = &s->dual;
	if (s->large_text || s->entry || ui_theme != UI_THEME_DARK || v->state == RS_TX_DENIED ||
	    v->aprs_tx || d->sel >= 2)
		return false;
	bool tx = v->state == RS_TX;
	bool show = d->hold != 2 && (tx || (d->card && !d->dismissed && d->source_pane < 2));
	int w = gfx_width(), h = gfx_height();
	bool big = h >= 280 && w >= 220;
	if (gfx_bpp() == 1) {
		if (!show || w < 128 || h < 64 || s->toast)
			return false;
		gfx_clear(0);
		pro_card(v, s, tx);
		return true;
	}
	if (!big && (h < 120 || w < 160))
		return false;
	if (d->classic) {
		if (!show || s->toast)
			return false;
		dual_classic(v, s);
		pro_card(v, s, tx);
		return true;
	}
	gfx_clear(PRO_BG);
	int top = big ? 23 : 13, gap = big ? 5 : 2;
	if ((s->locked || s->unread || s->no_battery || s->battery_pct <= 15 || v->state == RS_TX) &&
	    top < ui_layout.strip_h)
		top = ui_layout.strip_h;
	// The panes keep the full height whatever shows at the bottom: the key lock, talk back, a toast and a banner draw
	// over the last heard list. Reserving room for them shrank the panes below their minimum, so Home went back to
	// the classic layout every time one appeared.
	bool banner = s->banner.kind != UI_BANNER_NONE;
	bool status = s->toast || banner || (s->hints && (s->locked || d->back_to != UI_DUAL_NONE));
	int bottom = h - 1, pane_bottom = h - (big ? 86 : 25);
#if CONFIG_VOLUME_BAR
	if (s->volbar >= 0) {
		bottom = RFOUNDRY_VOLUME_B && s->volbar_b >= 0 ? ui_volume_bars_y() : ui_layout.hint_y;
		if (pane_bottom > bottom)
			pane_bottom = bottom;
	}
#endif
	int ph = (pane_bottom - top - 2 * gap) / 2;
	if (ph < (big ? 90 : 28))
		return false;
#if CONFIG_VOLUME_BAR
	if (s->volbar >= 0)
		ui_hint_draws++;	// the bottom is reserved for the volume bar
#endif
	pro_strip(v, s, top - 1);
	for (int i = 0; i < 2; i++)
		pro_pane(s, i, top + i * (ph + gap), ph, show, tx && i == d->sel);
	pro_history(s, top + 2 * (ph + gap), bottom, show);
	if (show)
		pro_card(v, s, tx);
	if (status)
		ui_draw_bottom(s, dual_hint(v, s));
	if (banner)
		ui_draw_banner(s);
	return true;
}
