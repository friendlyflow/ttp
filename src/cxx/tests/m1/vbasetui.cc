// virtual bases (Q22, batch 3, step (d)): gdb's tui windows as tui-data.h, tui-command.h and tui-status.h have them: the
// mixins noscroll, nofocus, oneline, nobox, always_visible each a public virtual tui_win_info with final overrides,
// tui_cmd_window and tui_status_window joining three and four of them, their own overrides (one calling the base's by
// its class, one a virtual function of the virtual base); tui_win_info's pure functions, a protected default
// constructor, default member initializers, members with constructors and destructors (its title, its handle's
// deleter), non-virtual methods calling virtual ones, the windows in a list of tui_win_info *, deleted through it; as
// g++'s (dynamic_cast, which tui_cmd_win () uses, is Q23: not here)
extern "C" int printf (const char *, ...);
extern "C" int strcmp (const char *, const char *);
static int trail;
struct title_str {
  char buf[16]; int n;
  title_str () : n (0) { buf[0] = 0; }
  ~title_str () { trail = trail * 10 + n % 10; }
  void set (const char *s) { n = 0; while (s[n] && n < 15) { buf[n] = s[n]; n++; } buf[n] = 0; }
};
struct window { int lines; window (int l) : lines (l) {} };
struct curses_deleter { void operator() (window *w) const { if (w) { trail = trail * 10 + 7; delete w; } } };
struct handle_ptr {
  window *p;
  handle_ptr () : p (nullptr) {}
  ~handle_ptr () { curses_deleter d; d (p); }
  void reset (window *w) { curses_deleter d; d (p); p = w; }
};
static bool tui_active = true;
struct tui_win_info {
protected:
  tui_win_info () = default;
  virtual void rerender () { printf ("rerender %s %d\n", name (), height); }
public:
  virtual ~tui_win_info () = default;
  virtual void refresh_window () { printf ("refresh %s\n", name ()); }
  virtual void make_visible (bool visible) { if (visible) handle.reset (new window (height)); else handle.reset (nullptr); }
  virtual const char *name () const = 0;
  virtual int max_height () const { return 24; }
  virtual int min_height () const { return 3; }
  int max_width () const { return 80 - box_size (); }
  int min_width () const { return 3; }
  virtual bool can_box () const { return true; }
  int box_width () const { return can_box () ? 1 : 0; }
  int box_size () const { return 2 * box_width (); }
  virtual void resize (int h, int w, int ox, int oy) { height = h; width = w; x = ox; y = oy; rerender (); }
  bool is_visible () const { return handle.p != nullptr && tui_active; }
  virtual bool can_focus () const { return true; }
  virtual void update_tab_width () {}
  void set_highlight (bool highlight) { is_highlighted = highlight; }
  void forward_scroll (int n) { if (can_scroll ()) do_scroll_vertical (n); else printf ("%s: no scroll\n", name ()); }
  void left_scroll (int n) { do_scroll_horizontal (-n); }
  virtual bool can_scroll () const { return true; }
  virtual void click (int mouse_x, int mouse_y, int mouse_button) {}
  void set_title (const char *t) { m_title.set (t); }
  const char *title () const { return m_title.buf; }
  handle_ptr handle;
  int width = 0;
  int height = 0;
  int x = 0;
  int y = 0;
  bool is_highlighted = false;
protected:
  virtual void do_scroll_vertical (int num_to_scroll) = 0;
  virtual void do_scroll_horizontal (int num_to_scroll) = 0;
private:
  title_str m_title;
};
struct tui_noscroll_window : public virtual tui_win_info {
public:
  virtual bool can_scroll () const final override { return false; }
protected:
  virtual void do_scroll_vertical (int num_to_scroll) final override {}
  virtual void do_scroll_horizontal (int n) final override { printf ("%s: horizontal %d\n", name (), n); }
};
struct tui_nofocus_window : public virtual tui_win_info {
public:
  virtual bool can_focus () const final override { return false; }
};
struct tui_oneline_window : public virtual tui_win_info {
  int max_height () const final override { return 1; }
  int min_height () const final override { return 1; }
};
struct tui_nobox_window : public virtual tui_win_info {
  bool can_box () const final override { return false; }
};
struct tui_always_visible_window : public virtual tui_win_info {
  virtual void make_visible (bool visible) final override { tui_win_info::make_visible (true); }
};
struct tui_cmd_window : public tui_noscroll_window, tui_nobox_window, tui_always_visible_window {
  tui_cmd_window () = default;
  const char *name () const override { return "cmd"; }
  void resize (int h, int w, int ox, int oy) override { tui_win_info::resize (h, w, ox, oy); start_line = h - 1; }
  virtual int min_height () const override
  {
    int preferred_min = tui_win_info::min_height ();
    int max = max_height ();
    return preferred_min <= max ? preferred_min : max;
  }
  int start_line = 0;
};
struct tui_status_window : public tui_nofocus_window, tui_noscroll_window, tui_oneline_window, tui_nobox_window {
  tui_status_window () = default;
  const char *name () const override { return "status"; }
  void rerender () override { printf ("status line %d %s\n", width, title ()); }
};
static void show (tui_win_info *w)
{
  printf ("%s box %d %d %d scroll %d focus %d height %d..%d width %d..%d visible %d\n", w->name (), w->can_box (),
          w->box_width (), w->box_size (), w->can_scroll (), w->can_focus (), w->min_height (), w->max_height (),
          w->min_width (), w->max_width (), w->is_visible ());
}
int main ()
{
  tui_win_info *list[2];
  tui_cmd_window *cmd = new tui_cmd_window;
  list[0] = cmd;
  list[1] = new tui_status_window;
  list[1]->set_title ("st");
  for (int i = 0; i < 2; i++) {
    show (list[i]);
    list[i]->make_visible (false);
    list[i]->resize (10 + i, 70, i, 2 * i);
    list[i]->forward_scroll (3);
    list[i]->left_scroll (2);
    list[i]->set_highlight (i == 0);
    list[i]->refresh_window ();
    show (list[i]);
  }
  printf ("%d %d %d %d\n", cmd->start_line, cmd->height, cmd->is_highlighted, strcmp (cmd->title (), ""));
  tui_noscroll_window *ns = cmd;
  tui_nobox_window *nb = cmd;
  printf ("%d %d %s %s\n", ns->can_box (), nb->can_scroll (), ns->name (), nb->title ());
  for (int i = 0; i < 2; i++) delete list[i];
  printf ("%d\n", trail);
  return 0;
}
