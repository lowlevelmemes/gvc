/* v-lex.cc -- V lexical analyzer.
   Copyright (C) 2026 Free Software Foundation, Inc.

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

#include "v-system.h"
#include "v-lex.h"

namespace vfe {

static const struct { const char *name; TokKind kind; } keywords[] = {
  { "as", K_AS }, { "asm", K_ASM }, { "assert", K_ASSERT },
  { "atomic", K_ATOMIC }, { "break", K_BREAK }, { "const", K_CONST },
  { "continue", K_CONTINUE }, { "defer", K_DEFER }, { "dump", K_DUMP },
  { "else", K_ELSE }, { "enum", K_ENUM }, { "false", K_FALSE },
  { "fn", K_FN }, { "for", K_FOR }, { "go", K_GO }, { "goto", K_GOTO },
  { "if", K_IF }, { "import", K_IMPORT }, { "in", K_IN },
  { "interface", K_INTERFACE }, { "is", K_IS }, { "isreftype", K_ISREFTYPE },
  { "lock", K_LOCK }, { "match", K_MATCH }, { "module", K_MODULE },
  { "mut", K_MUT }, { "nil", K_NIL }, { "none", K_NONE }, { "or", K_OR },
  { "pub", K_PUB }, { "return", K_RETURN }, { "rlock", K_RLOCK },
  { "select", K_SELECT }, { "shared", K_SHARED }, { "sizeof", K_SIZEOF },
  { "spawn", K_SPAWN }, { "static", K_STATIC }, { "struct", K_STRUCT },
  { "true", K_TRUE }, { "type", K_TYPE }, { "typeof", K_TYPEOF },
  { "union", K_UNION }, { "unsafe", K_UNSAFE }, { "volatile", K_VOLATILE },
  { "__global", K_GLOBAL }, { "__offsetof", K_OFFSETOF },
  { "_likely_", K_LIKELY }, { "_unlikely_", K_UNLIKELY },
};

bool
tok_is_keyword (TokKind k)
{
  return k >= K_FIRST_KEYWORD && k < K_LAST_KEYWORD;
}

bool
keyword_name_p (const std::string &name)
{
  for (auto &kw : keywords)
    if (name == kw.name)
      return true;
  return false;
}

const char *
tok_kind_name (TokKind k)
{
  if (tok_is_keyword (k))
    for (auto &kw : keywords)
      if (kw.kind == k)
	return kw.name;
  switch (k)
    {
    case T_EOF: return "end of file";
    case T_NAME: return "name";
    case T_INT: return "integer literal";
    case T_FLOAT: return "float literal";
    case T_STRING: return "string literal";
    case T_CHAR: return "rune literal";
    case T_STR_BEGIN: case T_STR_MID: case T_STR_END:
      return "string interpolation";
    case T_AT_NAME: return "@ variable";
    case T_HASH_LINE: return "# directive";
    case T_ATTR_OPEN: return "@[";
    case T_DOLLAR: return "$";
    case T_LPAREN: return "(";
    case T_RPAREN: return ")";
    case T_LBRACE: return "{";
    case T_RBRACE: return "}";
    case T_LBRACKET: return "[";
    case T_RBRACKET: return "]";
    case T_HASH_LBRACKET: return "#[";
    case T_COMMA: return ",";
    case T_SEMI: return ";";
    case T_COLON: return ":";
    case T_DOT: return ".";
    case T_DOTDOT: return "..";
    case T_ELLIPSIS: return "...";
    case T_QUESTION: return "?";
    case T_NOT: return "!";
    case T_NOT_IN: return "!in";
    case T_NOT_IS: return "!is";
    case T_PLUS: return "+";
    case T_MINUS: return "-";
    case T_STAR: return "*";
    case T_SLASH: return "/";
    case T_PERCENT: return "%";
    case T_POW: return "**";
    case T_AMP: return "&";
    case T_PIPE: return "|";
    case T_CARET: return "^";
    case T_TILDE: return "~";
    case T_SHL: return "<<";
    case T_SHR: return ">>";
    case T_USHR: return ">>>";
    case T_AND: return "&&";
    case T_OR: return "||";
    case T_ARROW: return "<-";
    case T_EQ: return "==";
    case T_NE: return "!=";
    case T_LT: return "<";
    case T_LE: return "<=";
    case T_GT: return ">";
    case T_GE: return ">=";
    case T_ASSIGN: return "=";
    case T_DECL_ASSIGN: return ":=";
    case T_PLUS_ASSIGN: return "+=";
    case T_MINUS_ASSIGN: return "-=";
    case T_STAR_ASSIGN: return "*=";
    case T_SLASH_ASSIGN: return "/=";
    case T_PERCENT_ASSIGN: return "%=";
    case T_POW_ASSIGN: return "**=";
    case T_AMP_ASSIGN: return "&=";
    case T_PIPE_ASSIGN: return "|=";
    case T_CARET_ASSIGN: return "^=";
    case T_SHL_ASSIGN: return "<<=";
    case T_SHR_ASSIGN: return ">>=";
    case T_USHR_ASSIGN: return ">>>=";
    case T_AND_ASSIGN: return "&&=";
    case T_OR_ASSIGN: return "||=";
    case T_INC: return "++";
    case T_DEC: return "--";
    default: return "token";
    }
}

unsigned
utf8_decode (const unsigned char *s, size_t avail, int *len)
{
  unsigned c = s[0];
  if (c < 0x80 || avail < 2)
    {
      *len = 1;
      return c;
    }
  if ((c & 0xe0) == 0xc0)
    {
      *len = 2;
      return ((c & 0x1f) << 6) | (s[1] & 0x3f);
    }
  if ((c & 0xf0) == 0xe0 && avail >= 3)
    {
      *len = 3;
      return ((c & 0x0f) << 12) | ((s[1] & 0x3f) << 6) | (s[2] & 0x3f);
    }
  if ((c & 0xf8) == 0xf0 && avail >= 4)
    {
      *len = 4;
      return ((c & 0x07) << 18) | ((s[1] & 0x3f) << 12)
	     | ((s[2] & 0x3f) << 6) | (s[3] & 0x3f);
    }
  *len = 1;
  return c;
}

void
utf8_append (std::string &out, unsigned cp)
{
  if (cp < 0x80)
    out += (char) cp;
  else if (cp < 0x800)
    {
      out += (char) (0xc0 | (cp >> 6));
      out += (char) (0x80 | (cp & 0x3f));
    }
  else if (cp < 0x10000)
    {
      out += (char) (0xe0 | (cp >> 12));
      out += (char) (0x80 | ((cp >> 6) & 0x3f));
      out += (char) (0x80 | (cp & 0x3f));
    }
  else
    {
      out += (char) (0xf0 | (cp >> 18));
      out += (char) (0x80 | ((cp >> 12) & 0x3f));
      out += (char) (0x80 | ((cp >> 6) & 0x3f));
      out += (char) (0x80 | (cp & 0x3f));
    }
}

namespace {

struct InterpState
{
  char quote;
  char str_kind;
  int depth;
  /* Open parentheses and brackets, in which a `:' is that of a named
     argument or a map, not a format specifier.  */
  int nest = 0;
  std::string fmt;
};

class Lexer
{
public:
  Lexer (const char *fname, const char *buf, size_t len,
	 std::vector<Token> &out)
    : fname_ (fname), buf_start_ (buf), p_ (buf), end_ (buf + len),
      line_start_ (buf),
      line_ (1), cur_line_started_ (0), toks_ (out), ok_ (true),
      nl_ (true), line_delta_ (0), cur_fname_ (fname)
  {}

  bool run ();

private:
  const char *fname_;
  const char *buf_start_ = nullptr;
  const char *p_;
  const char *end_;
  const char *line_start_;
  int line_;
  int cur_line_started_;
  std::vector<Token> &toks_;
  bool ok_;
  bool nl_;
  /* `#line N "file"`: the reported line is line_ + line_delta_, in
     CUR_FNAME_.  */
  int line_delta_;
  const char *cur_fname_;
  std::vector<InterpState> interp_;
  bool line_directive (const std::string &s);

  location_t loc_at (const char *pos);
  location_t here () { return loc_at (p_); }
  void error (location_t loc, const char *msg, const char *arg = NULL);
  void push (TokKind k, location_t loc, std::string val = std::string ());
  int peekc (int n = 0)
  {
    return p_ + n < end_ ? (unsigned char) p_[n] : -1;
  }
  void newline () { line_++; line_start_ = p_; }
  bool skip_space_and_comments ();
  void lex_name ();
  void lex_number ();
  void lex_char ();
  void lex_string_body (char quote, char str_kind, location_t start,
			bool continuing);
  bool lex_escape (std::string &out, char quote);
  void lex_operator ();
};

location_t
Lexer::loc_at (const char *pos)
{
  if (cur_line_started_ != line_)
    {
      linemap_line_start (line_table, line_ + line_delta_, 120);
      cur_line_started_ = line_;
    }
  return linemap_position_for_column (line_table, pos - line_start_ + 1);
}

void
Lexer::error (location_t loc, const char *msg, const char *arg)
{
  if (arg)
    error_at (loc, msg, arg);
  else
    error_at (loc, "%s", msg);
  ok_ = false;
}

void
Lexer::push (TokKind k, location_t loc, std::string val)
{
  Token t;
  t.kind = k;
  t.loc = loc;
  t.val = std::move (val);
  t.nl_before = nl_;
  t.str_kind = 0;
  t.end = p_ - buf_start_;
  nl_ = false;
  toks_.push_back (std::move (t));
}

/* Skip white space and comments.  Returns false at end of input.  */

bool
Lexer::skip_space_and_comments ()
{
  while (p_ < end_)
    {
      char c = *p_;
      if (c == '\n')
	{
	  p_++;
	  newline ();
	  nl_ = true;
	}
      else if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v')
	p_++;
      else if (c == '/' && peekc (1) == '/')
	{
	  while (p_ < end_ && *p_ != '\n')
	    p_++;
	}
      else if (c == '/' && peekc (1) == '*')
	{
	  location_t start = here ();
	  int depth = 1;
	  p_ += 2;
	  while (p_ < end_ && depth > 0)
	    {
	      if (*p_ == '/' && peekc (1) == '/')
		p_ += 2;
	      else if (*p_ == '/' && peekc (1) == '*')
		{
		  depth++;
		  p_ += 2;
		}
	      else if (*p_ == '*' && peekc (1) == '/')
		{
		  depth--;
		  p_ += 2;
		}
	      else if (*p_ == '\n')
		{
		  p_++;
		  newline ();
		  nl_ = true;
		}
	      else
		p_++;
	    }
	  if (depth > 0)
	    error (start, "unterminated comment");
	}
      else
	return true;
    }
  return false;
}

static bool
is_name_start (int c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'
	 || c >= 0x80;
}

static bool
is_name_char (int c)
{
  return is_name_start (c) || (c >= '0' && c <= '9');
}

static TokKind
lookup_keyword (const std::string &s)
{
  for (auto &kw : keywords)
    if (s == kw.name)
      return kw.kind;
  return T_NAME;
}

void
Lexer::lex_name ()
{
  location_t loc = here ();
  const char *start = p_;
  while (p_ < end_ && is_name_char ((unsigned char) *p_))
    p_++;
  std::string s (start, p_ - start);

  /* Raw and C string prefixes.  */
  if ((s == "r" || s == "c") && p_ < end_ && (*p_ == '\'' || *p_ == '"'))
    {
      char q = *p_++;
      lex_string_body (q, s[0], loc, false);
      return;
    }
  push (lookup_keyword (s), loc, s);
}

void
Lexer::lex_number ()
{
  location_t loc = here ();
  std::string s;
  bool is_float = false;
  if (*p_ == '0' && (peekc (1) == 'x' || peekc (1) == 'X'
		     || peekc (1) == 'b' || peekc (1) == 'B'
		     || peekc (1) == 'o' || peekc (1) == 'O'))
    {
      s += '0';
      s += (char) TOLOWER (p_[1]);
      p_ += 2;
      while (p_ < end_ && (ISXDIGIT (*p_) || *p_ == '_'))
	{
	  if (*p_ != '_')
	    s += *p_;
	  p_++;
	}
      push (T_INT, loc, s);
      return;
    }
  while (p_ < end_ && (ISDIGIT (*p_) || *p_ == '_'))
    {
      if (*p_ != '_')
	s += *p_;
      p_++;
    }
  if (p_ < end_ && *p_ == '.' && peekc (1) != '.'
      && ISDIGIT (peekc (1)))
    {
      is_float = true;
      s += *p_++;
      while (p_ < end_ && (ISDIGIT (*p_) || *p_ == '_'))
	{
	  if (*p_ != '_')
	    s += *p_;
	  p_++;
	}
    }
  else if (p_ < end_ && *p_ == '.'
	   && (peekc (1) == 'e' || peekc (1) == 'E')
	   && (ISDIGIT (peekc (2))
	       || ((peekc (2) == '+' || peekc (2) == '-')
		   && ISDIGIT (peekc (3)))))
    {
      /* `1.e-6`, as with the official compiler: `1.` and an exponent.  */
      is_float = true;
      s += *p_++;
      s += '0';
    }
  else if (p_ < end_ && *p_ == '.' && peekc (1) != '.'
	   && !is_name_start (peekc (1)))
    {
      /* `1.` is a float literal too.  */
      is_float = true;
      s += *p_++;
      s += '0';
    }
  if (p_ < end_ && (*p_ == 'e' || *p_ == 'E')
      && (ISDIGIT (peekc (1))
	  || ((peekc (1) == '+' || peekc (1) == '-') && ISDIGIT (peekc (2)))))
    {
      is_float = true;
      s += *p_++;
      if (*p_ == '+' || *p_ == '-')
	s += *p_++;
      while (p_ < end_ && (ISDIGIT (*p_) || *p_ == '_'))
	{
	  if (*p_ != '_')
	    s += *p_;
	  p_++;
	}
    }
  push (is_float ? T_FLOAT : T_INT, loc, s);
}

/* Lex an escape sequence after the backslash.  */

bool
Lexer::lex_escape (std::string &out, char quote)
{
  if (p_ >= end_)
    return false;
  char c = *p_++;
  switch (c)
    {
    case 'n': out += '\n'; return true;
    case 't': out += '\t'; return true;
    case 'r': out += '\r'; return true;
    case 'a': out += '\a'; return true;
    case 'b': out += '\b'; return true;
    case 'f': out += '\f'; return true;
    case 'v': out += '\v'; return true;
    case 'e': out += '\x1b'; return true;
    case '\\': out += '\\'; return true;
    case '\'': out += '\''; return true;
    case '"': out += '"'; return true;
    case '`': out += '`'; return true;
    case '$': out += '$'; return true;
    case '{': out += '{'; return true;
    case '\n':
      /* A backslash at the end of a line continues the string and
	 skips the leading white space of the next line.  */
      newline ();
      while (p_ < end_ && (*p_ == ' ' || *p_ == '\t'))
	p_++;
      return true;
    case 'x':
      {
	unsigned v = 0;
	int n = 0;
	while (n < 2 && p_ < end_ && ISXDIGIT (*p_))
	  {
	    v = v * 16 + hex_value (*p_++);
	    n++;
	  }
	if (n == 0)
	  return false;
	out += (char) v;
	return true;
      }
    case 'u':
    case 'U':
      {
	int want = c == 'u' ? 4 : 8;
	unsigned v = 0;
	int n = 0;
	while (n < want && p_ < end_ && ISXDIGIT (*p_))
	  {
	    v = v * 16 + hex_value (*p_++);
	    n++;
	  }
	if (n != want)
	  return false;
	utf8_append (out, v);
	return true;
      }
    default:
      if (c >= '0' && c <= '7')
	{
	  unsigned v = c - '0';
	  int n = 1;
	  while (n < 3 && p_ < end_ && *p_ >= '0' && *p_ <= '7')
	    {
	      v = v * 8 + (*p_++ - '0');
	      n++;
	    }
	  out += (char) (v & 0xff);
	  return true;
	}
      (void) quote;
      return false;
    }
}

void
Lexer::lex_char ()
{
  location_t loc = here ();
  p_++;	/* Skip the backtick.  */
  std::string s;
  while (p_ < end_ && *p_ != '`')
    {
      if (*p_ == '\n')
	break;
      if (*p_ == '\\')
	{
	  p_++;
	  if (!lex_escape (s, '`'))
	    error (loc, "invalid escape sequence in rune literal");
	}
      else
	s += *p_++;
    }
  if (p_ >= end_ || *p_ != '`')
    {
      error (loc, "unterminated rune literal");
      return;
    }
  p_++;
  push (T_CHAR, loc, s);
}

/* Lex the body of a string after the opening quote (or after the `}'
   closing an interpolation, if CONTINUING).  */

void
Lexer::lex_string_body (char quote, char str_kind, location_t start,
			bool continuing)
{
  std::string s;
  location_t loc = continuing ? here () : start;
  while (true)
    {
      if (p_ >= end_)
	{
	  error (start, "unterminated string literal");
	  return;
	}
      char c = *p_;
      if (c == quote)
	{
	  p_++;
	  if (continuing)
	    {
	      push (T_STR_END, loc, s);
	      toks_.back ().fmt = interp_.back ().fmt;
	      interp_.pop_back ();
	    }
	  else
	    {
	      push (T_STRING, loc, s);
	      toks_.back ().str_kind = str_kind;
	      toks_.back ().quote = quote;
	    }
	  return;
	}
      if (c == '\n')
	{
	  s += c;
	  p_++;
	  newline ();
	  continue;
	}
      if (c == '\\' && str_kind != 'r')
	{
	  p_++;
	  if (!lex_escape (s, quote))
	    error (here (), "invalid escape sequence in string literal");
	  continue;
	}
      if (c == '$' && peekc (1) == '{' && str_kind != 'r')
	{
	  p_ += 2;
	  if (continuing)
	    {
	      push (T_STR_MID, loc, s);
	      toks_.back ().fmt = interp_.back ().fmt;
	      interp_.back ().fmt.clear ();
	      interp_.back ().depth = 0;
	      interp_.back ().nest = 0;
	    }
	  else
	    {
	      push (T_STR_BEGIN, loc, s);
	      toks_.back ().str_kind = str_kind;
	      toks_.back ().quote = quote;
	      InterpState st;
	      st.quote = quote;
	      st.str_kind = str_kind;
	      st.depth = 0;
	      interp_.push_back (st);
	    }
	  return;
	}
      s += c;
      p_++;
    }
}

void
Lexer::lex_operator ()
{
  location_t loc = here ();
  int c = *p_;
  int c1 = peekc (1);
  int c2 = peekc (2);
  int c3 = peekc (3);
  auto op = [&] (TokKind k, int n) { p_ += n; push (k, loc); };

  switch (c)
    {
    case '(':
    case '[':
      if (!interp_.empty ())
	interp_.back ().nest++;
      op (c == '(' ? T_LPAREN : T_LBRACKET, 1);
      return;
    case ')':
    case ']':
      if (!interp_.empty () && interp_.back ().nest > 0)
	interp_.back ().nest--;
      op (c == ')' ? T_RPAREN : T_RBRACKET, 1);
      return;
    case '{':
      if (!interp_.empty ())
	interp_.back ().depth++;
      op (T_LBRACE, 1);
      return;
    case '}':
      if (!interp_.empty ())
	{
	  if (interp_.back ().depth == 0)
	    {
	      p_++;
	      lex_string_body (interp_.back ().quote,
			       interp_.back ().str_kind, loc, true);
	      return;
	    }
	  interp_.back ().depth--;
	}
      op (T_RBRACE, 1);
      return;
    case ',': op (T_COMMA, 1); return;
    case ';': op (T_SEMI, 1); return;
    case '~': op (T_TILDE, 1); return;
    case '?': op (T_QUESTION, 1); return;
    case '$': op (T_DOLLAR, 1); return;
    case ':':
      if (c1 == '=')
	op (T_DECL_ASSIGN, 2);
      else if (!interp_.empty () && interp_.back ().depth == 0
	       && interp_.back ().nest == 0)
	{
	  /* A format specifier inside an interpolation.  */
	  p_++;
	  std::string spec;
	  int paren = 0;
	  while (p_ < end_ && (*p_ != '}' || paren > 0))
	    {
	      if (*p_ == '(')
		paren++;
	      else if (*p_ == ')')
		paren--;
	      spec += *p_++;
	    }
	  interp_.back ().fmt = spec;
	}
      else
	op (T_COLON, 1);
      return;
    case '.':
      if (ISDIGIT (c1))
	{
	  /* `.5` is a float literal unless it follows an operand.  */
	  TokKind prev = toks_.empty () ? T_EOF : toks_.back ().kind;
	  if (!(prev == T_NAME || prev == T_INT || prev == T_FLOAT
		|| prev == T_RPAREN || prev == T_RBRACKET || prev == T_RBRACE
		|| prev == T_STRING || prev == T_CHAR || prev == T_STR_END)
	      || nl_)
	    {
	      std::string s = "0.";
	      p_++;
	      while (p_ < end_ && (ISDIGIT (*p_) || *p_ == '_'))
		{
		  if (*p_ != '_')
		    s += *p_;
		  p_++;
		}
	      if (p_ < end_ && (*p_ == 'e' || *p_ == 'E'))
		{
		  s += *p_++;
		  if (p_ < end_ && (*p_ == '+' || *p_ == '-'))
		    s += *p_++;
		  while (p_ < end_ && ISDIGIT (*p_))
		    s += *p_++;
		}
	      push (T_FLOAT, loc, s);
	      return;
	    }
	}
      if (c1 == '.' && c2 == '.')
	op (T_ELLIPSIS, 3);
      else if (c1 == '.')
	op (T_DOTDOT, 2);
      else
	op (T_DOT, 1);
      return;
    case '+':
      if (c1 == '+') op (T_INC, 2);
      else if (c1 == '=') op (T_PLUS_ASSIGN, 2);
      else op (T_PLUS, 1);
      return;
    case '-':
      if (c1 == '-') op (T_DEC, 2);
      else if (c1 == '=') op (T_MINUS_ASSIGN, 2);
      else op (T_MINUS, 1);
      return;
    case '*':
      if (c1 == '*' && c2 == '=') op (T_POW_ASSIGN, 3);
      else if (c1 == '*') op (T_POW, 2);
      else if (c1 == '=') op (T_STAR_ASSIGN, 2);
      else op (T_STAR, 1);
      return;
    case '/':
      if (c1 == '=') op (T_SLASH_ASSIGN, 2);
      else op (T_SLASH, 1);
      return;
    case '%':
      if (c1 == '=') op (T_PERCENT_ASSIGN, 2);
      else op (T_PERCENT, 1);
      return;
    case '^':
      if (c1 == '=') op (T_CARET_ASSIGN, 2);
      else op (T_CARET, 1);
      return;
    case '&':
      if (c1 == '&' && c2 == '=') op (T_AND_ASSIGN, 3);
      else if (c1 == '&') op (T_AND, 2);
      else if (c1 == '=') op (T_AMP_ASSIGN, 2);
      else op (T_AMP, 1);
      return;
    case '|':
      if (c1 == '|' && c2 == '=') op (T_OR_ASSIGN, 3);
      else if (c1 == '|') op (T_OR, 2);
      else if (c1 == '=') op (T_PIPE_ASSIGN, 2);
      else op (T_PIPE, 1);
      return;
    case '=':
      if (c1 == '=') op (T_EQ, 2);
      else op (T_ASSIGN, 1);
      return;
    case '!':
      if (c1 == '=')
	op (T_NE, 2);
      else if (c1 == 'i' && (c2 == 'n' || c2 == 's')
	       && !is_name_char (c3))
	op (c2 == 'n' ? T_NOT_IN : T_NOT_IS, 3);
      else
	op (T_NOT, 1);
      return;
    case '<':
      if (c1 == '<' && c2 == '=') op (T_SHL_ASSIGN, 3);
      else if (c1 == '<') op (T_SHL, 2);
      else if (c1 == '=') op (T_LE, 2);
      else if (c1 == '-') op (T_ARROW, 2);
      else op (T_LT, 1);
      return;
    case '>':
      if (c1 == '>' && c2 == '>' && c3 == '=') op (T_USHR_ASSIGN, 4);
      else if (c1 == '>' && c2 == '>') op (T_USHR, 3);
      else if (c1 == '>' && c2 == '=') op (T_SHR_ASSIGN, 3);
      else if (c1 == '>') op (T_SHR, 2);
      else if (c1 == '=') op (T_GE, 2);
      else op (T_GT, 1);
      return;
    default:
      break;
    }
  char buf[8];
  snprintf (buf, sizeof buf, "%c", c);
  error (loc, "unexpected character %qs", buf);
  p_++;
}

static bool
is_pseudo_variable (const std::string &s)
{
  static const char *const names[] = {
    "FN", "METHOD", "MOD", "STRUCT", "FILE", "DIR", "LINE", "FILE_LINE",
    "LOCATION", "COLUMN", "VEXE", "VEXEROOT", "VHASH", "VCURRENTHASH",
    "VMOD_FILE", "VMODHASH", "VMODROOT", "BUILD_DATE", "BUILD_TIME",
    "BUILD_TIMESTAMP", "OS", "CCOMPILER", "BACKEND", "PLATFORM", "VROOT",
    "VMODULE", NULL
  };
  for (int i = 0; names[i]; i++)
    if (s == names[i])
      return true;
  return false;
}

bool
Lexer::run ()
{
  /* Skip a UTF-8 byte order mark and a #! line.  */
  if (end_ - p_ >= 3 && (unsigned char) p_[0] == 0xef
      && (unsigned char) p_[1] == 0xbb && (unsigned char) p_[2] == 0xbf)
    p_ += 3, line_start_ = p_;
  if (end_ - p_ >= 2 && p_[0] == '#' && p_[1] == '!')
    while (p_ < end_ && *p_ != '\n')
      p_++;

  while (true)
    {
      if (!skip_space_and_comments ())
	break;
      int c = (unsigned char) *p_;
      if (is_name_start (c))
	lex_name ();
      else if (ISDIGIT (c))
	lex_number ();
      else if (c == '\'' || c == '"')
	{
	  location_t loc = here ();
	  p_++;
	  lex_string_body ((char) c, 0, loc, false);
	}
      else if (c == '`')
	lex_char ();
      else if (c == '@')
	{
	  location_t loc = here ();
	  if (peekc (1) == '[')
	    {
	      p_ += 2;
	      push (T_ATTR_OPEN, loc);
	      continue;
	    }
	  p_++;
	  const char *start = p_;
	  while (p_ < end_ && is_name_char ((unsigned char) *p_))
	    p_++;
	  std::string s (start, p_ - start);
	  if (s.empty ())
	    {
	      error (loc, "unexpected %<@%>");
	      continue;
	    }
	  if (is_pseudo_variable (s))
	    push (T_AT_NAME, loc, s);
	  else
	    /* @name escapes a keyword used as an identifier.  As with the
	       official compiler, the `@` is part of the name: `@type` and
	       `type` are two fields.  */
	    push (T_NAME, loc, "@" + s);
	}
      else if (c == '#')
	{
	  location_t loc = here ();
	  if (peekc (1) == '[')
	    {
	      p_ += 2;
	      push (T_HASH_LBRACKET, loc);
	      continue;
	    }
	  p_++;
	  const char *start = p_;
	  while (p_ < end_ && *p_ != '\n')
	    p_++;
	  std::string s (start, p_ - start);
	  while (!s.empty () && (s.back () == '\r' || s.back () == ' '))
	    s.pop_back ();
	  if (!line_directive (s))
	    push (T_HASH_LINE, loc, s);
	}
      else
	lex_operator ();
    }
  if (!interp_.empty ())
    error (here (), "unterminated string interpolation");
  location_t loc = here ();
  nl_ = true;
  push (T_EOF, loc);
  return ok_;
}

/* `#line N` or `#line N "file"`, from a compiler that generated V: the
   next line is line N of FILE (or of the current file).  */

bool
Lexer::line_directive (const std::string &s)
{
  if (s.compare (0, 5, "line ") != 0)
    return false;
  size_t i = 5;
  while (i < s.size () && s[i] == ' ')
    i++;
  if (i >= s.size () || !ISDIGIT (s[i]))
    return false;
  long n = 0;
  while (i < s.size () && ISDIGIT (s[i]))
    n = n * 10 + (s[i++] - '0');
  while (i < s.size () && s[i] == ' ')
    i++;
  if (i < s.size () && s[i] == '"')
    {
      size_t e = s.find ('"', i + 1);
      if (e == std::string::npos)
	return false;
      cur_fname_ = xstrdup (s.substr (i + 1, e - i - 1).c_str ());
    }
  /* The directive's own line is line_; the next one is N.  */
  line_delta_ = (int) n - (line_ + 1);
  linemap_add (line_table, LC_RENAME_VERBATIM, 0, cur_fname_,
	       line_ + 1 + line_delta_);
  cur_line_started_ = 0;
  return true;
}

} // anonymous namespace

static std::map<std::string, std::string> sources;

const std::string *
source_text (const std::string &filename)
{
  auto it = sources.find (filename);
  return it == sources.end () ? nullptr : &it->second;
}

bool
lex_file (const char *filename, const char *buf, size_t len,
	  std::vector<Token> &toks)
{
  static bool first_file = true;
  linemap_add (line_table, first_file ? LC_ENTER : LC_RENAME, 0,
	       filename, 1);
  first_file = false;
  sources[filename] = std::string (buf, len);
  Lexer lx (filename, buf, len, toks);
  return lx.run ();
}

} // namespace vfe
