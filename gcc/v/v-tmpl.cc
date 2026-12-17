/* V templates, $tmpl('file'), for the V front end.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

GCC is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

/* $tmpl('file') expands the text template FILE, at compile time, into V
   code that renders it with the variables of the function that it is in,
   as the official V compiler does: the template is compiled to the source
   of a block expression, which is parsed and lowered where the $tmpl is.

   A template is text, each line of which is output with a newline, but
   for its directives: `@include 'file'` includes another template, `@if
   cond`, `@else`, `@for cond` and `@end` (or `@endif`, `@endfor`) make
   blocks, also with braces, and in a line, `@name`, `@name.field`,
   `@f(args)`, `@{expr}` and `${expr}` interpolate V expressions, `@@` is
   an `@`.  An .html template also has comments, and <script> and <style>
   blocks, which it outputs as they are, `@js 'url'` and `@css 'url'`, and
   the shorthands `.class {`, `#id {` and `span.class {` for divisions and
   spans.  */

#include "v-system.h"
#include "v-lower.h"

namespace vfe {

namespace {

bool
is_letter (char c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool
ident_start (char c)
{
  return is_letter (c) || c == '_';
}

bool
ident_part (char c)
{
  return is_letter (c) || (c >= '0' && c <= '9') || c == '_';
}

std::string
trim (const std::string &s)
{
  size_t b = 0, e = s.size ();
  while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n'))
    b++;
  while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r'
		   || s[e - 1] == '\n'))
    e--;
  return s.substr (b, e - b);
}

bool
starts_with (const std::string &s, const std::string &p)
{
  return s.compare (0, p.size (), p) == 0;
}

bool
ends_with (const std::string &s, const std::string &p)
{
  return s.size () >= p.size ()
	 && s.compare (s.size () - p.size (), p.size (), p) == 0;
}

std::string
replace_all (std::string s, const std::string &from, const std::string &to)
{
  for (size_t p = s.find (from); p != std::string::npos;
       p = s.find (from, p + to.size ()))
    s.replace (p, from.size (), to);
  return s;
}

/* The position of the directive D in LINE, spelled as one rather than as
   the start of a longer name, which may go on with one of ALIASES.  */

size_t
directive_pos (const std::string &line, const std::string &d,
	       const std::vector<std::string> &aliases)
{
  size_t start = 0;
  while (true)
    {
      size_t pos = line.find (d, start);
      if (pos == std::string::npos)
	return pos;
      size_t end = pos + d.size ();
      if (end == line.size () || !ident_part (line[end]))
	return pos;
      for (auto &a : aliases)
	{
	  size_t after = end + a.size ();
	  if (line.compare (end, a.size (), a) == 0
	      && (after == line.size () || !ident_part (line[after])))
	    return pos;
	}
      start = pos + 1;
    }
}

bool
has_directive (const std::string &line, const std::string &d,
	       const std::vector<std::string> &aliases = {})
{
  return directive_pos (line, d, aliases) != std::string::npos;
}

/* The end, past the closing CLOSE, of the balanced group that starts at
   START with OPEN, or npos.  */

size_t
balanced_end (const std::string &line, size_t start, char open, char close)
{
  if (start >= line.size () || line[start] != open)
    return std::string::npos;
  int depth = 0;
  char quote = 0;
  for (size_t i = start; i < line.size ();)
    {
      char c = line[i];
      if (c == '\\')
	{
	  i += 2;
	  continue;
	}
      if (quote)
	{
	  if (c == quote)
	    quote = 0;
	  i++;
	  continue;
	}
      if (c == '\'' || c == '"' || c == '`')
	{
	  quote = c;
	  i++;
	  continue;
	}
      if (c == open)
	depth++;
      else if (c == close && --depth == 0)
	return i + 1;
      i++;
    }
  return std::string::npos;
}

/* The end of `name.field(args)[i]` from START, when it is more than a
   name, or npos.  */

size_t
complex_at_end (const std::string &line, size_t start)
{
  size_t i = start;
  if (i >= line.size () || !ident_start (line[i]))
    return std::string::npos;
  i++;
  while (i < line.size () && ident_part (line[i]))
    i++;
  bool complex = false;
  while (i + 1 < line.size () && line[i] == '.' && ident_start (line[i + 1]))
    {
      i += 2;
      complex = true;
      while (i < line.size () && ident_part (line[i]))
	i++;
    }
  while (i < line.size ())
    {
      if (line[i] == '[' || line[i] == '(')
	{
	  size_t e = balanced_end (line, i, line[i], line[i] == '[' ? ']' : ')');
	  if (e == std::string::npos)
	    return std::string::npos;
	  i = e;
	  complex = true;
	  continue;
	}
      if (i + 1 < line.size () && line[i] == '.' && ident_start (line[i + 1]))
	{
	  i += 2;
	  while (i < line.size () && ident_part (line[i]))
	    i++;
	  continue;
	}
      break;
    }
  return complex ? i : std::string::npos;
}

/* `@expr.field`, `@f(args)`, `@a[i]` and `@(expr)` as `@{...}`.  */

std::string
rewrite_complex_at (const std::string &line)
{
  std::string b;
  size_t i = 0;
  while (i < line.size ())
    {
      if (line[i] != '@' || (i > 0 && line[i - 1] == '\\')
	  || i + 1 >= line.size ())
	{
	  b += line[i++];
	  continue;
	}
      char next = line[i + 1];
      if (next == '@')
	{
	  b += "@@";
	  i += 2;
	  continue;
	}
      if (next == '{')
	{
	  b += '@';
	  i++;
	  continue;
	}
      if (next == '(')
	{
	  size_t e = balanced_end (line, i + 1, '(', ')');
	  if (e != std::string::npos && e > i + 2)
	    {
	      b += "@{" + line.substr (i + 2, e - 1 - (i + 2)) + "}";
	      i = e;
	      continue;
	    }
	  b += '@';
	  i++;
	  continue;
	}
      size_t e = complex_at_end (line, i + 1);
      if (e != std::string::npos)
	{
	  b += "@{" + line.substr (i + 1, e - (i + 1)) + "}";
	  i = e;
	  continue;
	}
      b += '@';
      i++;
    }
  return b;
}

/* A `$` that starts no interpolation, which the V string that a template
   line becomes keeps as text.  */

const char *const literal_dollar = "\x01V_TMPL_DOLLAR\x01";

std::string
mark_bare_dollars (const std::string &line)
{
  std::string b;
  size_t i = 0;
  while (i < line.size ())
    {
      if (i + 1 < line.size () && (line[i] == '@' || line[i] == '$')
	  && line[i + 1] == '{')
	{
	  size_t e = balanced_end (line, i + 1, '{', '}');
	  if (e != std::string::npos)
	    {
	      b += line.substr (i, e - i);
	      i = e;
	      continue;
	    }
	}
      if (line[i] == '$' && i + 1 < line.size () && ident_start (line[i + 1]))
	{
	  b += literal_dollar;
	  i++;
	  continue;
	}
      b += line[i++];
    }
  return b;
}

bool
is_keyword (const std::string &n)
{
  static const char *const kw[]
    = { "if", "else", "for", "in", "match", "fn", "return", "mut", "or", "is",
	"as", "type", "struct", "enum", "interface", "module", "import", "pub",
	"const", "true", "false", "none", "go", "spawn", "defer", "unsafe",
	"assert", "break", "continue", "map", "chan", "select", "lock", "rlock",
	"shared", "atomic", "asm", "goto", "union" };
  for (const char *k : kw)
    if (n == k)
      return true;
  return false;
}

/* `$name` of a keyword as `${@name}`.  */

std::string
escape_keyword_names (const std::string &line)
{
  std::string b;
  size_t i = 0;
  while (i < line.size ())
    {
      char c = line[i];
      if (c == '$' && i > 0 && line[i - 1] == '\\')
	{
	  b += c;
	  i++;
	  continue;
	}
      if (c == '$' && i + 1 < line.size () && ident_start (line[i + 1]))
	{
	  size_t j = i + 1;
	  while (j < line.size () && ident_part (line[j]))
	    j++;
	  std::string n = line.substr (i + 1, j - i - 1);
	  if (is_keyword (n))
	    {
	      b += "${@" + n + "}";
	      i = j;
	      continue;
	    }
	}
      b += c;
      i++;
    }
  return b;
}

/* The template line LINE as the content of a V string literal.  */

std::string
line_content (const std::string &line0)
{
  std::string line = mark_bare_dollars (rewrite_complex_at (line0));
  std::string b;
  size_t i = 0;
  while (i < line.size ())
    {
      char c = line[i];
      if ((c == '$' || c == '@') && i + 1 < line.size () && line[i + 1] == '{')
	{
	  size_t e = balanced_end (line, i + 1, '{', '}');
	  if (e != std::string::npos)
	    {
	      b += '$';
	      b += line.substr (i + 1, e - (i + 1));
	      i = e;
	      continue;
	    }
	}
      if (c == '\\')
	{
	  b += "\\\\";
	  i++;
	  continue;
	}
      if (c == '\'')
	{
	  b += "\\'";
	  i++;
	  continue;
	}
      if (c == '@')
	{
	  if (i + 1 < line.size () && line[i + 1] == '@')
	    {
	      b += '@';
	      i += 2;
	      continue;
	    }
	  if (i + 1 < line.size ())
	    {
	      char next = line[i + 1];
	      if (next == '{')
		{
		  b += '$';
		  i++;
		  continue;
		}
	      if (ident_start (next))
		{
		  size_t end = i + 2;
		  while (end < line.size () && ident_part (line[end]))
		    end++;
		  b += "${" + line.substr (i + 1, end - i - 1) + "}";
		  i = end;
		  continue;
		}
	    }
	  b += '@';
	  i++;
	  continue;
	}
      if (c == '$' && i + 1 < line.size () && line[i + 1] == '$')
	{
	  /* As the official V compiler has it, which keeps the backslash
	     of the unknown escape `\@`.  */
	  b += "\\\\@";
	  i += 2;
	  continue;
	}
      b += c;
      i++;
    }
  return replace_all (escape_keyword_names (b), literal_dollar, "\\$");
}

std::string
comment_line (const std::string &line)
{
  std::string s = replace_all (mark_bare_dollars (line), "\\", "\\\\");
  s = replace_all (s, "'", "\\'");
  return replace_all (s, literal_dollar, "\\$");
}

bool
html_open_tag (const std::string &name, const std::string &s)
{
  std::string t = trim (s);
  size_t len = t.size ();
  if (len < name.size () || len < 2 || t[0] != '<' || t[len - 1] != '>'
      || t[len - 2] == '/')
    return false;
  std::string sub = t.substr (1, len - 2);
  if (sub.find_first_of ("<>") != std::string::npos)
    return false;
  if (sub == name)
    return true;
  return sub.size () > name.size () && sub.compare (0, name.size () + 1,
						    name + " ") == 0;
}

/* A control line: `@if cond`, `@for cond`, `@else`, with an optional
   brace, or an inline `{ body }`.  */

struct Control
{
  std::string header, prefix, body;
  bool has_body = false, opens = false, closes = false;
};

Control
parse_control (const std::string &line, const std::string &d, bool is_else)
{
  Control c;
  size_t pos = directive_pos (line, d, {});
  if (pos == std::string::npos)
    return c;
  c.prefix = line.substr (0, pos);
  std::string rest = trim (line.substr (pos + d.size ()));
  auto head = [&] (const std::string &h) {
    std::string t = trim (h);
    if (!is_else)
      return t;
    return t.empty () ? std::string ("else") : "else " + t;
  };
  if (rest.empty ())
    {
      c.header = head ("");
      return c;
    }
  if (ends_with (rest, "{"))
    {
      c.header = head (rest.substr (0, rest.size () - 1));
      c.opens = true;
      return c;
    }
  size_t open = rest.find ('{');
  size_t close = rest.rfind ('}');
  if (!ends_with (rest, "}") || open == std::string::npos || close < open)
    {
      c.header = head (rest);
      return c;
    }
  c.header = head (rest.substr (0, open));
  c.body = trim (rest.substr (open + 1, close - open - 1));
  c.has_body = open + 1 < close;
  c.opens = c.closes = true;
  return c;
}

bool
read_lines (const std::string &path, std::vector<std::string> &lines)
{
  FILE *f = fopen (path.c_str (), "rb");
  if (!f)
    return false;
  std::string data;
  char buf[4096];
  size_t n;
  while ((n = fread (buf, 1, sizeof buf, f)) > 0)
    data.append (buf, n);
  fclose (f);
  size_t start = 0;
  while (start < data.size ())
    {
      size_t nl = data.find ('\n', start);
      if (nl == std::string::npos)
	nl = data.size ();
      std::string l = data.substr (start, nl - start);
      if (!l.empty () && l.back () == '\r')
	l.pop_back ();
      lines.push_back (l);
      start = nl + 1;
    }
  return true;
}

std::string
dir_of (const std::string &path)
{
  size_t sl = path.rfind ('/');
  return sl == std::string::npos ? std::string (".") : path.substr (0, sl);
}

bool
file_exists (const std::string &path)
{
  FILE *f = fopen (path.c_str (), "rb");
  if (f)
    fclose (f);
  return f != nullptr;
}

struct TmplLine
{
  std::string text, path;
};

/* The lines that `@include 'file'` in LINE, of the template in DIR,
   stands for; ERR on failure.  */

bool
expand_include (const TmplLine &line, std::set<std::string> &seen,
		std::vector<TmplLine> &out, std::string &err)
{
  const std::string &l = line.text;
  size_t ip = l.find ("@include ");
  size_t q = ip + 9;
  while (q < l.size () && (l[q] == ' ' || l[q] == '\t'))
    q++;
  if (q >= l.size () || (l[q] != '\'' && l[q] != '"'))
    {
      err = "path for @include must be quoted with ' or \"";
      return false;
    }
  size_t e = l.find (l[q], q + 1);
  if (e == std::string::npos)
    {
      err = "path for @include must be quoted with ' or \"";
      return false;
    }
  std::string name = l.substr (q + 1, e - q - 1);
  std::string ext;
  size_t dot = name.rfind ('.');
  size_t slash = name.rfind ('/');
  if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
    ext = name.substr (dot);
  else
    ext = ".html";
  if (ends_with (name, ext))
    name = name.substr (0, name.size () - ext.size ());
  std::string dir = dir_of (line.path);
  std::string path = dir + "/" + name + ext;
  if (!file_exists (path))
    {
      /* Partials by their names from the `templates' directory that the
	 including template is in.  */
      for (std::string d = dir; !d.empty () && d != "/"; d = dir_of (d))
	{
	  size_t s = d.rfind ('/');
	  if ((s == std::string::npos ? d : d.substr (s + 1)) == "templates")
	    {
	      if (file_exists (d + "/" + name + ext))
		path = d + "/" + name + ext;
	      break;
	    }
	  if (s == std::string::npos)
	    break;
	}
    }
  if (seen.count (path))
    {
      err = "a recursive call is being made on template " + name;
      return false;
    }
  std::vector<std::string> content;
  if (!read_lines (path, content))
    {
      err = "template include '" + name + ext + "' could not be opened ("
	    + path + ")";
      return false;
    }
  seen.insert (path);
  for (auto &c : content)
    {
      TmplLine tl = { c, path };
      if (c.find ("@include ") != std::string::npos)
	{
	  if (!expand_include (tl, seen, out, err))
	    return false;
	}
      else
	out.push_back (tl);
    }
  seen.erase (path);
  return true;
}

} // anonymous namespace

/* Compile the template file PATH to the V source of an expression that
   renders it, or to an empty string, with ERR set, on failure.  */

std::string
compile_template (const std::string &path, std::string &err)
{
  std::vector<std::string> raw;
  if (!read_lines (path, raw))
    {
      err = "reading from template " + path + " failed";
      return "";
    }
  std::vector<TmplLine> lines;
  for (auto &l : raw)
    lines.push_back ({ l, path });
  static int counter;
  std::string parts = "tmpl_parts_" + std::to_string (++counter);
  std::string start = "\t" + parts + " << '";
  std::string end = "'\n";
  std::string src = "if true {\nmut " + parts + " := []string{}\n" + start;
  enum State { SIMPLE, HTML, CSS, JS } state = SIMPLE;
  if (ends_with (path, ".html") || ends_with (path, ".HTML"))
    state = HTML;
  enum Brace { CONTROL, SPAN, DIV };
  std::vector<Brace> braces;
  bool in_comment = false;
  std::set<std::string> seen;
  seen.insert (path);
  for (size_t i = 0; i < lines.size (); i++)
    {
      std::string line = lines[i].text;
      std::string t = trim (line);
      if (state != SIMPLE)
	{
	  if (html_open_tag ("style", line))
	    state = CSS;
	  else if (t == "</style>")
	    state = HTML;
	  else if (html_open_tag ("script", line))
	    state = JS;
	  else if (t == "</script>")
	    state = HTML;
	}
      if (state == HTML)
	{
	  if (in_comment)
	    {
	      if (line.find ("-->") != std::string::npos)
		in_comment = false;
	      src += comment_line (line) + "\n";
	      continue;
	    }
	  if (line.find ("<!--") != std::string::npos)
	    {
	      if (line.find ("-->") == std::string::npos)
		in_comment = true;
	      src += comment_line (line) + "\n";
	      continue;
	    }
	}
      if (line.find ("@include ") != std::string::npos)
	{
	  std::vector<TmplLine> inc;
	  if (!expand_include (lines[i], seen, inc, err))
	    return "";
	  lines.erase (lines.begin () + i);
	  lines.insert (lines.begin () + i, inc.begin (), inc.end ());
	  i--;
	  continue;
	}
      if (state != CSS && starts_with (t, "@import "))
	{
	  std::string l = line;
	  size_t p = l.find ("@import");
	  l.replace (p, 7, "@@import");
	  src += line_content (l) + "\n";
	  continue;
	}
      auto close_block = [&] () {
	src += end + "}\n" + start;
      };
      auto control = [&] (const Control &c, const std::string &head) {
	src += end + head + " {\n" + start;
	if (c.has_body)
	  src += line_content (c.prefix + c.body) + "\n";
	if (c.closes)
	  close_block ();
	else if (c.opens)
	  braces.push_back (CONTROL);
      };
      if (t == "}" && !braces.empty () && braces.back () == CONTROL)
	{
	  close_block ();
	  braces.pop_back ();
	  continue;
	}
      if (line.find ("@if ") != std::string::npos)
	{
	  Control c = parse_control (line, "@if", false);
	  control (c, "if " + c.header);
	  continue;
	}
      if (has_directive (line, "@end", { "if", "for" }))
	{
	  close_block ();
	  if (!braces.empty () && braces.back () == CONTROL)
	    braces.pop_back ();
	  continue;
	}
      if (has_directive (line, "@else"))
	{
	  Control c = parse_control (line, "@else", true);
	  src += end + "} " + c.header + " {\n" + start;
	  if (c.has_body)
	    src += line_content (c.prefix + c.body) + "\n";
	  if (c.closes)
	    {
	      close_block ();
	      if (!braces.empty () && braces.back () == CONTROL)
		braces.pop_back ();
	    }
	  continue;
	}
      if (has_directive (line, "@for"))
	{
	  Control c = parse_control (line, "@for", false);
	  control (c, "for " + c.header);
	  continue;
	}
      if (state == SIMPLE)
	{
	  src += line_content (line) + "\n";
	  continue;
	}
      if (line.find ("@js ") != std::string::npos)
	{
	  size_t p = line.find ("@js");
	  src += "<script src=\"" + line.substr (p + 5, line.size () - 1 - (p + 5))
		 + "\"></script>\n";
	  continue;
	}
      if (line.find ("@css ") != std::string::npos)
	{
	  size_t p = line.find ("@css");
	  src += "<link href=\"" + line.substr (p + 6, line.size () - 1 - (p + 6))
		 + "\" rel=\"stylesheet\" type=\"text/css\">\n";
	  continue;
	}
      if (state == HTML)
	{
	  auto between = [&] (const std::string &a) {
	    size_t s = line.find (a);
	    size_t e = line.find ('{', s + a.size ());
	    return trim (line.substr (s + a.size (), e - s - a.size ()));
	  };
	  if (starts_with (t, "span.") && ends_with (line, "{"))
	    {
	      src += "<span class=\"" + between ("span.") + "\">\n";
	      braces.push_back (SPAN);
	      continue;
	    }
	  if (starts_with (t, ".") && ends_with (line, "{"))
	    {
	      src += "<div class=\"" + between (".") + "\">\n";
	      braces.push_back (DIV);
	      continue;
	    }
	  if (starts_with (t, "#") && ends_with (line, "{"))
	    {
	      src += "<div id=\"" + between ("#") + "\">\n";
	      braces.push_back (DIV);
	      continue;
	    }
	  if (t == "}")
	    {
	      if (!braces.empty () && braces.back () == SPAN)
		{
		  src += "</span>\n";
		  braces.pop_back ();
		}
	      else
		{
		  src += "</div>\n";
		  if (!braces.empty () && braces.back () == DIV)
		    braces.pop_back ();
		}
	      continue;
	    }
	}
      if (state == CSS)
	{
	  src += replace_all (replace_all (line, ".$", ".@"), "'", "\\'")
		 + "\n";
	  continue;
	}
      src += line_content (line) + "\n";
    }
  src += end + parts + ".join('')\n} else {\n''\n}\n";
  return src;
}

} // namespace vfe
