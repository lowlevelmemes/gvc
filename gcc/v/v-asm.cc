/* v-asm.cc -- V inline assembly.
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

/* An `asm` block of V:

     asm [volatile] [goto] ARCH [raw] [intel] {
	 instructions
	 ; outputs
	 ; inputs
	 ; clobbers
	 ; goto labels
     }

   becomes a GNU extended asm statement, the way V's C backend writes it.
   Structured x86 instructions are written destination first, with bare
   register names: they are turned into AT&T syntax (operands reversed,
   `%` before registers, `$` before immediates, `disp(base, index, scale)`
   for `[base + index*scale + disp]`), and the operand aliases become
   `%[alias]`.  `intel` blocks keep Intel syntax, and `raw` blocks pass
   their quoted GNU templates through.  Operands are written
   `constraint (expression) as alias` or `[alias] "constraint" (expr)`.  */

#include "v-system.h"
#include "stringpool.h"
#include "stmt.h"
#include "gimple-expr.h"
#include "v-lower.h"

namespace vfe {

struct AsmIO
{
  std::string constraint;
  std::string expr;
  std::string alias;
};

static bool
ident_start (char c)
{
  return ISALPHA (c) || c == '_';
}

static bool
ident_char (char c)
{
  return ISALNUM (c) || c == '_';
}

static std::string
trim (const std::string &s)
{
  size_t b = 0, e = s.size ();
  while (b < e && ISSPACE (s[b]))
    b++;
  while (e > b && ISSPACE (s[e - 1]))
    e--;
  return s.substr (b, e - b);
}

static bool
is_ident (const std::string &s)
{
  if (s.empty () || !ident_start (s[0]))
    return false;
  for (char c : s)
    if (!ident_char (c))
      return false;
  return true;
}

static bool
all_digits (const std::string &s, size_t from = 0)
{
  if (from >= s.size ())
    return false;
  for (size_t i = from; i < s.size (); i++)
    if (!ISDIGIT (s[i]))
      return false;
  return true;
}

static bool
is_x86 (const std::string &arch)
{
  static const char *const names[] = { "amd64", "x64", "x86_64", "i386",
				       "i486", "i586", "i686", "x86",
				       "x86_32", "ia-32", "ia32" };
  for (auto *n : names)
    if (arch == n)
      return true;
  return false;
}

static bool
is_arm64 (const std::string &arch)
{
  return arch == "arm64" || arch == "aarch64";
}

static bool
is_riscv (const std::string &arch)
{
  return arch == "rv64" || arch == "riscv64";
}

static bool
is_x86_register (const std::string &name)
{
  static const char *const regs[] = {
    "al", "ah", "ax", "eax", "rax", "bl", "bh", "bx", "ebx", "rbx", "cl",
    "ch", "cx", "ecx", "rcx", "dl", "dh", "dx", "edx", "rdx", "sil", "si",
    "esi", "rsi", "dil", "di", "edi", "rdi", "spl", "sp", "esp", "rsp",
    "bpl", "bp", "ebp", "rbp", "rip", "eiz", "riz", "eflags", "flags", "cs",
    "ss", "ds", "es", "fs", "gs", "st" };
  for (auto *r : regs)
    if (name == r)
      return true;
  if (name.size () == 2 && name[0] == 'k' && name[1] >= '0' && name[1] <= '7')
    return true;
  if (name.size () == 4 && name.compare (0, 3, "bnd") == 0 && name[3] >= '0'
      && name[3] <= '3')
    return true;
  static const struct { const char *prefix; int lo, hi; } banks[] = {
    { "r", 8, 32 }, { "xmm", 0, 32 }, { "ymm", 0, 32 }, { "zmm", 0, 32 },
    { "mm", 0, 8 }, { "st", 0, 8 }, { "tmm", 0, 8 }, { "cr", 0, 16 },
    { "dr", 0, 16 } };
  for (auto &b : banks)
    {
      size_t pl = strlen (b.prefix);
      if (name.size () > pl && name.compare (0, pl, b.prefix) == 0)
	{
	  size_t end = name.size ();
	  if (!strcmp (b.prefix, "r")
	      && (name[end - 1] == 'b' || name[end - 1] == 'w'
		  || name[end - 1] == 'd'))
	    end--;
	  std::string num = name.substr (pl, end - pl);
	  if (all_digits (num))
	    {
	      int n = atoi (num.c_str ());
	      return n >= b.lo && n < b.hi;
	    }
	}
    }
  return false;
}

static bool
is_number (const std::string &s)
{
  if (s.empty ())
    return false;
  size_t start = s[0] == '+' || s[0] == '-' ? 1 : 0;
  if (start >= s.size ())
    return false;
  if (s.compare (start, 2, "0x") == 0)
    {
      if (s.size () == start + 2)
	return false;
      for (size_t i = start + 2; i < s.size (); i++)
	if (!ISXDIGIT (s[i]))
	  return false;
      return true;
    }
  return all_digits (s, start);
}

static std::string
strip_comments (const std::string &s)
{
  std::string out;
  char quote = 0;
  for (size_t i = 0; i < s.size (); i++)
    {
      char c = s[i];
      if (quote)
	{
	  out += c;
	  if (c == '\\' && i + 1 < s.size ())
	    out += s[++i];
	  else if (c == quote)
	    quote = 0;
	  continue;
	}
      if (c == '\'' || c == '"')
	{
	  quote = c;
	  out += c;
	  continue;
	}
      if (c == '/' && i + 1 < s.size () && s[i + 1] == '/')
	{
	  while (i < s.size () && s[i] != '\n')
	    i++;
	  if (i < s.size ())
	    out += '\n';
	  continue;
	}
      if (c == '/' && i + 1 < s.size () && s[i + 1] == '*')
	{
	  out += ' ';
	  i += 2;
	  int depth = 1;
	  for (; i < s.size () && depth > 0; i++)
	    {
	      if (s[i] == '\n')
		out += '\n';
	      else if (s[i] == '/' && i + 1 < s.size () && s[i + 1] == '*')
		{
		  depth++;
		  i++;
		}
	      else if (s[i] == '*' && i + 1 < s.size () && s[i + 1] == '/')
		{
		  depth--;
		  i++;
		}
	    }
	  i--;
	  continue;
	}
      out += c;
    }
  return out;
}

static std::vector<std::string>
split_sections (const std::string &s)
{
  std::vector<std::string> out;
  size_t start = 0;
  char quote = 0;
  for (size_t i = 0; i < s.size (); i++)
    {
      char c = s[i];
      if (quote)
	{
	  if (c == '\\')
	    i++;
	  else if (c == quote)
	    quote = 0;
	  continue;
	}
      if (c == '\'' || c == '"')
	quote = c;
      else if (c == ';')
	{
	  out.push_back (s.substr (start, i - start));
	  start = i + 1;
	}
    }
  out.push_back (s.substr (start));
  return out;
}

static std::vector<std::string>
split_operands (const std::string &s)
{
  std::vector<std::string> out;
  size_t start = 0;
  int depth = 0;
  char quote = 0;
  for (size_t i = 0; i < s.size (); i++)
    {
      char c = s[i];
      if (quote)
	{
	  if (c == '\\')
	    i++;
	  else if (c == quote)
	    quote = 0;
	  continue;
	}
      if (c == '\'' || c == '"' || c == '`')
	quote = c;
      else if (c == '[' || c == '(')
	depth++;
      else if (c == ']' || c == ')')
	depth--;
      else if (c == ',' && depth == 0)
	{
	  out.push_back (trim (s.substr (start, i - start)));
	  start = i + 1;
	}
    }
  out.push_back (trim (s.substr (start)));
  return out;
}

static std::vector<std::string>
words (const std::string &s)
{
  std::vector<std::string> out;
  std::string cur;
  for (char c : s)
    {
      if (ISSPACE (c) || c == ',')
	{
	  if (!cur.empty ())
	    out.push_back (cur);
	  cur.clear ();
	}
      else
	cur += c;
    }
  if (!cur.empty ())
    out.push_back (cur);
  return out;
}

/* The templates of a raw block: the text of its double-quoted strings,
   with C escapes.  */

static std::vector<std::string>
raw_templates (const std::string &s)
{
  std::vector<std::string> out;
  for (size_t i = 0; i < s.size (); i++)
    {
      if (s[i] != '"')
	continue;
      std::string t;
      for (i++; i < s.size () && s[i] != '"'; i++)
	{
	  if (s[i] == '\\' && i + 1 < s.size ())
	    {
	      i++;
	      switch (s[i])
		{
		case 'n': t += '\n'; break;
		case 't': t += '\t'; break;
		case 'r': t += '\r'; break;
		case '0': t += '\0'; break;
		default: t += s[i]; break;
		}
	      continue;
	    }
	  t += s[i];
	}
      out.push_back (t);
    }
  return out;
}

static std::vector<AsmIO>
parse_ios (const std::string &s, bool is_output)
{
  std::vector<AsmIO> ios;
  size_t i = 0;
  while (i < s.size ())
    {
      while (i < s.size () && (ISSPACE (s[i]) || s[i] == ','))
	i++;
      if (i >= s.size ())
	break;
      std::string named;
      if (s[i] == '[')
	{
	  size_t close = s.find (']', i + 1);
	  if (close == std::string::npos)
	    break;
	  named = trim (s.substr (i + 1, close - i - 1));
	  i = close + 1;
	  while (i < s.size () && ISSPACE (s[i]))
	    i++;
	}
      std::string constraint = is_output ? "+r" : "r";
      if (i < s.size () && s[i] != '(')
	{
	  size_t b = i;
	  while (i < s.size () && !ISSPACE (s[i]) && s[i] != '(')
	    i++;
	  constraint = s.substr (b, i - b);
	  if (constraint.size () >= 2
	      && (constraint[0] == '"' || constraint[0] == '\'')
	      && constraint.back () == constraint[0])
	    constraint = constraint.substr (1, constraint.size () - 2);
	  while (i < s.size () && ISSPACE (s[i]))
	    i++;
	}
      if (i >= s.size () || s[i] != '(')
	break;
      i++;
      size_t b = i;
      int depth = 1;
      char quote = 0;
      for (; i < s.size () && depth > 0; i++)
	{
	  char c = s[i];
	  if (quote)
	    {
	      if (c == '\\')
		i++;
	      else if (c == quote)
		quote = 0;
	    }
	  else if (c == '\'' || c == '"')
	    quote = c;
	  else if (c == '(')
	    depth++;
	  else if (c == ')' && --depth == 0)
	    break;
	}
      if (i >= s.size ())
	break;
      AsmIO io;
      io.constraint = constraint;
      io.expr = trim (s.substr (b, i - b));
      i++;
      while (i < s.size () && ISSPACE (s[i]))
	i++;
      io.alias = !named.empty () ? named
		 : is_ident (io.expr) ? io.expr : std::string ();
      if (named.empty () && i + 2 <= s.size () && s.compare (i, 2, "as") == 0
	  && (i + 2 == s.size () || ISSPACE (s[i + 2])))
	{
	  i += 2;
	  while (i < s.size () && ISSPACE (s[i]))
	    i++;
	  size_t a = i;
	  while (i < s.size () && ident_char (s[i]))
	    i++;
	  io.alias = s.substr (a, i - a);
	}
      ios.push_back (io);
    }
  return ios;
}

/* Lowering of structured instructions.  */

static size_t
instruction_start (const std::string &line)
{
  size_t i = 0;
  if (i < line.size () && line[i] == '.')
    i++;
  if (i >= line.size () || (!ident_start (line[i]) && !ISDIGIT (line[i])))
    return 0;
  i++;
  while (i < line.size () && ident_char (line[i]))
    i++;
  if (i >= line.size () || line[i] != ':')
    return 0;
  i++;
  while (i < line.size () && ISSPACE (line[i]))
    i++;
  return i;
}

typedef std::set<std::string> Aliases;

static std::string
lower_atoms (const std::string &s, const std::string &arch,
	     const Aliases &aliases, bool extended)
{
  std::string out;
  char quote = 0;
  for (size_t i = 0; i < s.size ();)
    {
      char c = s[i];
      if (quote)
	{
	  out += c;
	  if (c == '\\' && i + 1 < s.size ())
	    out += s[++i];
	  else if (c == quote)
	    quote = 0;
	  i++;
	  continue;
	}
      if (c == '\'' || c == '"')
	{
	  quote = c;
	  out += c;
	  i++;
	  continue;
	}
      if (ident_start (c))
	{
	  size_t b = i;
	  while (i < s.size () && ident_char (s[i]))
	    i++;
	  std::string w = s.substr (b, i - b);
	  if (aliases.count (w))
	    out += "%[" + w + "]";
	  else if (is_x86 (arch) && is_x86_register (w))
	    out += (extended ? "%%" : "%") + w;
	  else
	    out += w;
	  continue;
	}
      out += c;
      i++;
    }
  return out;
}

static std::string
lower_address (const std::string &src, const std::string &arch,
	       const Aliases &aliases, bool extended)
{
  if (is_arm64 (arch))
    return "[" + lower_atoms (trim (src), arch, aliases, extended) + "]";
  if (!is_x86 (arch) && !is_riscv (arch))
    return "[" + src + "]";
  std::vector<std::string> parts;
  size_t start = 0;
  for (size_t i = 0; i <= src.size (); i++)
    if (i == src.size () || src[i] == '+')
      {
	parts.push_back (trim (src.substr (start, i - start)));
	start = i + 1;
      }
  if (parts.size () == 1)
    return "(" + lower_atoms (parts[0], arch, aliases, extended) + ")";
  std::string base, index, scale, disp;
  for (auto &part : parts)
    {
      size_t star = part.find ('*');
      if (star != std::string::npos)
	{
	  index = lower_atoms (trim (part.substr (0, star)), arch, aliases,
			       extended);
	  scale = trim (part.substr (star + 1));
	}
      else if (is_number (part))
	disp = part;
      else if (base.empty ())
	base = lower_atoms (part, arch, aliases, extended);
      else if (index.empty () && (is_x86_register (part)
				  || aliases.count (part)))
	{
	  index = lower_atoms (part, arch, aliases, extended);
	  scale = "1";
	}
      else
	disp = lower_atoms (part, arch, aliases, extended);
    }
  if (!index.empty ())
    return disp + "(" + base + ", " + index + ", " + scale + ")";
  return disp + "(" + base + ")";
}

static bool
local_label_ref (const std::string &s, std::string *out)
{
  /* V writes b1/f2 for GNU's 1b/2f.  */
  if (s.size () < 2 || (s[0] != 'b' && s[0] != 'f') || !all_digits (s, 1))
    return false;
  *out = s.substr (1) + s.substr (0, 1);
  return true;
}

static bool
quoted_label (const std::string &s, std::string *out)
{
  if (s.size () < 3 || (s[0] != '\'' && s[0] != '"') || s.back () != s[0])
    return false;
  std::string l = s.substr (1, s.size () - 2);
  if ((l.size () >= 2 && l[0] == '%' && all_digits (l, 1)) || is_ident (l)
      || (l.size () >= 2 && (l.back () == 'f' || l.back () == 'b')
	  && all_digits (l.substr (0, l.size () - 1))))
    {
      *out = l;
      return true;
    }
  return false;
}

static std::string
lower_operand (const std::string &src, const std::string &arch,
	       const Aliases &aliases, bool extended, bool directive)
{
  std::string op = trim (src);
  std::string lab;
  if (op.size () >= 2 && op[0] == '`' && op.back () == '`')
    {
      std::string lit = "'" + op.substr (1, op.size () - 2) + "'";
      return !directive && is_x86 (arch) ? "$" + lit : lit;
    }
  if (is_riscv (arch) && op.size () > 1 && op[0] == 'f' && all_digits (op, 1)
      && atoi (op.c_str () + 1) < 32)
    return lower_atoms (op, arch, aliases, extended);
  if (local_label_ref (op, &lab) || quoted_label (op, &lab))
    return lab;
  if (is_x86 (arch))
    {
      size_t colon = op.find (':');
      if (colon != std::string::npos && colon > 0)
	{
	  std::string seg = trim (op.substr (0, colon));
	  std::string addr = trim (op.substr (colon + 1));
	  if ((seg == "cs" || seg == "ds" || seg == "es" || seg == "fs"
	       || seg == "gs" || seg == "ss")
	      && addr.size () >= 2 && addr[0] == '[' && addr.back () == ']')
	    return (extended ? "%%" : "%") + seg + ":"
		   + lower_address (addr.substr (1, addr.size () - 2), arch,
				    aliases, extended);
	}
    }
  if (op.size () >= 2 && op[0] == '[' && op.back () == ']')
    return lower_address (op.substr (1, op.size () - 2), arch, aliases,
			  extended);
  if (is_number (op))
    {
      if (directive)
	return op;
      if (is_arm64 (arch))
	return "#" + op;
      if (is_x86 (arch))
	return "$" + op;
      return op;
    }
  return lower_atoms (op, arch, aliases, extended);
}

static bool
is_branch (const std::string &insn)
{
  return insn.compare (0, 4, "call") == 0 || insn.compare (0, 1, "j") == 0;
}

static std::string
lower_line (const std::string &src, const std::string &arch,
	    const Aliases &aliases, bool extended, bool intel)
{
  std::string line = trim (src);
  if (line.empty () || line.back () == ':')
    return line;
  size_t is = instruction_start (line);
  std::string rest = line.substr (is);
  size_t split = 0;
  while (split < rest.size () && !ISSPACE (rest[split]))
    split++;
  std::string insn = rest.substr (0, split);
  std::string ops = trim (rest.substr (split));
  if ((is_x86 (arch) || intel) && insn == "lock" && !ops.empty ())
    {
      size_t n = 0;
      while (n < ops.size () && !ISSPACE (ops[n]))
	n++;
      insn += " " + ops.substr (0, n);
      ops = trim (ops.substr (n));
    }
  if (ops.empty ())
    return line.substr (0, is) + insn;
  std::vector<std::string> operands = split_operands (ops);
  std::vector<std::string> lowered;
  bool directive = insn[0] == '.';
  if (intel)
    {
      for (auto &o : operands)
	{
	  std::string op = trim (o), lab;
	  if (op.size () >= 2 && op[0] == '`' && op.back () == '`')
	    lowered.push_back ("'" + op.substr (1, op.size () - 2) + "'");
	  else if (local_label_ref (op, &lab) || quoted_label (op, &lab))
	    lowered.push_back (lab);
	  else
	    {
	      std::string out;
	      for (size_t i = 0; i < op.size ();)
		{
		  if (ident_start (op[i]))
		    {
		      size_t b = i;
		      while (i < op.size () && ident_char (op[i]))
			i++;
		      std::string w = op.substr (b, i - b);
		      /* %V substitutes a register without its `%'.  */
		      out += aliases.count (w) ? "%V[" + w + "]" : w;
		      continue;
		    }
		  if (extended && (op[i] == '{' || op[i] == '|' || op[i] == '}'))
		    out += '%';
		  out += op[i++];
		}
	      lowered.push_back (out);
	    }
	}
    }
  else
    {
      /* V's structured x86 assembly is destination-first; AT&T wants the
	 reverse order.  */
      if (is_x86 (arch) && !directive && operands.size () > 1)
	std::reverse (operands.begin (), operands.end ());
      for (auto &o : operands)
	{
	  std::string l = lower_operand (o, arch, aliases, extended,
					 directive);
	  std::string t = trim (o);
	  if (is_x86 (arch) && is_branch (insn)
	      && (aliases.count (t) || is_x86_register (t)))
	    l = "*" + l;
	  lowered.push_back (l);
	}
    }
  std::string out = line.substr (0, is) + insn + " ";
  for (size_t i = 0; i < lowered.size (); i++)
    out += (i ? ", " : "") + lowered[i];
  return out;
}

/* The operand of an asm statement: EXPR's value, or its storage for an
   output.  */

static tree
asm_operand (FnCtx &fc, const AsmIO &io, bool output, location_t loc)
{
  Expr *e = parse_expr_string (io.expr, loc);
  if (!e)
    {
      error_at (loc, "invalid %<asm%> operand %qs", io.expr.c_str ());
      return error_mark_node;
    }
  Value v = output ? lower_lvalue (fc, e) : lower_expr (fc, e);
  if (!v.ok ())
    return error_mark_node;
  if (output && !v.lvalue)
    {
      error_at (loc, "the %<asm%> output %qs is not a variable",
		io.expr.c_str ());
      return error_mark_node;
    }
  v = default_literal (v);
  return v.t;
}

void
lower_asm (FnCtx &fc, Stmt *s)
{
  /* Inline assembly does what it will with memory.  The official V
     compiler allows it in safe code.  */
  if (fc.unsafe_depth == 0 && !fc.discard && !translated_code (fc))
    unsafe_rule (fc, s->loc, Upstream::none,
		 "%<asm%> blocks are only allowed in %<unsafe%> code");
  bool is_volatile = false, is_goto = false, is_raw = false, is_intel = false;
  for (auto &w : s->asm_lines)
    {
      if (w == "volatile")
	is_volatile = true;
      else if (w == "goto")
	is_goto = true;
      else if (w == "raw")
	is_raw = true;
      else if (w == "intel")
	is_intel = true;
    }
  const std::string &arch = s->asm_arch;
  /* A block for another architecture cannot be compiled.  */
  bool for_target = comptime_ident_true (arch, false);
  if (!for_target && is_x86 (arch))
    for_target = comptime_ident_true (arch == "x86_64" || arch == "x64"
				      ? "amd64" : "i386", false);
  if (!for_target && is_arm64 (arch))
    for_target = comptime_ident_true ("arm64", false);
  if (!for_target && is_riscv (arch))
    for_target = comptime_ident_true ("rv64", false);
  if (!for_target)
    {
      error_at (s->loc, "this %<asm %s%> block is not for the target "
			"architecture", arch.c_str ());
      inform (s->loc, "guard it with %<$if %s {%>", arch.c_str ());
      return;
    }

  std::string body = strip_comments (s->text);
  std::vector<std::string> sections = split_sections (body);
  std::vector<std::string> templates;
  if (!sections.empty ())
    {
      if (is_raw)
	templates = raw_templates (sections[0]);
      else
	{
	  std::string line;
	  for (size_t i = 0; i <= sections[0].size (); i++)
	    if (i == sections[0].size () || sections[0][i] == '\n')
	      {
		std::string t = trim (line);
		if (!t.empty ())
		  templates.push_back (t);
		line.clear ();
	      }
	    else
	      line += sections[0][i];
	}
    }
  std::vector<AsmIO> outs, ins;
  if (sections.size () > 1)
    outs = parse_ios (sections[1], true);
  if (sections.size () > 2)
    ins = parse_ios (sections[2], false);
  std::vector<std::string> clobbers, labels;
  if (sections.size () > 3)
    clobbers = words (sections[3]);
  if (sections.size () > 4)
    labels = words (sections[4]);
  if (sections.size () > 5)
    error_at (s->loc, "an %<asm%> block has at most five sections");

  Aliases aliases;
  for (auto &io : outs)
    if (!io.alias.empty ())
      aliases.insert (io.alias);
  for (auto &io : ins)
    if (!io.alias.empty ())
      aliases.insert (io.alias);
  bool extended = sections.size () > 1 || is_goto;

  std::string text;
  if (is_intel)
    text += ".intel_syntax noprefix\n\t";
  for (auto &t : templates)
    {
      if (is_raw)
	{
	  text += t;
	  continue;
	}
      std::string l = lower_line (t, arch, aliases, extended, is_intel);
      if (is_goto)
	{
	  /* A branch to one of the labels: %l[label].  */
	  for (auto &lab : labels)
	    {
	      size_t sp = l.find (' ');
	      if (sp != std::string::npos && trim (l.substr (sp + 1)) == lab
		  && (is_branch (l.substr (0, sp)) || !is_x86 (arch)))
		l = l.substr (0, sp + 1) + "%l[" + lab + "]";
	    }
	}
      text += l + "\n\t";
    }
  if (is_intel)
    text += ".att_syntax prefix\n\t";

  tree outputs = NULL_TREE, inputs = NULL_TREE, clob = NULL_TREE;
  tree lab_list = NULL_TREE;
  for (auto &io : outs)
    {
      tree name = io.alias.empty () ? NULL_TREE
		  : build_string (io.alias.size (), io.alias.c_str ());
      tree c = build_string (io.constraint.size () + 1,
			     io.constraint.c_str ());
      tree v = asm_operand (fc, io, true, s->loc);
      outputs = chainon (outputs, build_tree_list (build_tree_list (name, c),
						   v));
    }
  for (auto &io : ins)
    {
      tree name = io.alias.empty () ? NULL_TREE
		  : build_string (io.alias.size (), io.alias.c_str ());
      tree c = build_string (io.constraint.size () + 1,
			     io.constraint.c_str ());
      tree v = asm_operand (fc, io, false, s->loc);
      inputs = chainon (inputs, build_tree_list (build_tree_list (name, c),
						 v));
    }
  for (auto &c : clobbers)
    clob = chainon (clob, build_tree_list (NULL_TREE,
					   build_string (c.size () + 1,
							 c.c_str ())));
  for (auto &l : labels)
    {
      fc.gotos.emplace (l, s->loc);
      tree &ld = fc.labels[l];
      if (!ld)
	{
	  ld = build_decl (s->loc, LABEL_DECL, get_identifier (l.c_str ()),
			   void_type_node);
	  DECL_CONTEXT (ld) = fc.fndecl;
	}
      TREE_USED (ld) = 1;
      lab_list = chainon (lab_list,
			  build_tree_list (build_string (l.size (), l.c_str ()),
					   ld));
    }
  for (tree t = outputs; t; t = TREE_CHAIN (t))
    if (TREE_VALUE (t) == error_mark_node)
      return;
  for (tree t = inputs; t; t = TREE_CHAIN (t))
    if (TREE_VALUE (t) == error_mark_node)
      return;

  tree str = build_string (text.size () + 1, text.c_str ());
  str = resolve_asm_operand_names (str, outputs, inputs, lab_list);

  /* Operands that live in memory must be addressable.  */
  unsigned nout = list_length (outputs), nin = list_length (inputs);
  const char **oconstraints = XALLOCAVEC (const char *, nout);
  unsigned i = 0;
  for (tree t = outputs; t; t = TREE_CHAIN (t), i++)
    {
      const char *c = TREE_STRING_POINTER (TREE_VALUE (TREE_PURPOSE (t)));
      oconstraints[i] = c;
      bool allows_mem, allows_reg, is_inout;
      if (parse_output_constraint (&c, i, nin, nout, &allows_mem, &allows_reg,
				   &is_inout, nullptr))
	{
	  if (!allows_reg)
	    v_mark_addressable (TREE_VALUE (t));
	}
      else
	return;
    }
  i = 0;
  for (tree t = inputs; t; t = TREE_CHAIN (t), i++)
    {
      const char *c = TREE_STRING_POINTER (TREE_VALUE (TREE_PURPOSE (t)));
      bool allows_mem, allows_reg;
      if (parse_input_constraint (&c, i, nin, nout, 0, oconstraints,
				  &allows_mem, &allows_reg, nullptr))
	{
	  if (!allows_reg && allows_mem)
	    v_mark_addressable (TREE_VALUE (t));
	}
      else
	return;
    }

  tree a = build5 (ASM_EXPR, void_type_node, str, outputs, inputs, clob,
		   lab_list);
  SET_EXPR_LOCATION (a, s->loc);
  if (!extended)
    ASM_BASIC_P (a) = 1;
  ASM_VOLATILE_P (a) = is_volatile || is_goto || outputs == NULL_TREE;
  TREE_SIDE_EFFECTS (a) = 1;
  fc.add (a);
}

} // namespace vfe
