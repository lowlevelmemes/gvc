/* v-parse.cc -- V parser.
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
#include "v-ast.h"

namespace vfe {

/* The name of the target system, as `$if` and @OS know it (v-module.cc).  */
std::string target_os_name ();

Expr *
new_expr (ExprKind k, location_t loc)
{
  Expr *e = new Expr ();
  e->kind = k;
  e->loc = loc;
  return e;
}

Stmt *
new_stmt (StmtKind k, location_t loc)
{
  Stmt *s = new Stmt ();
  s->kind = k;
  s->loc = loc;
  return s;
}

TypeRef *
new_typeref (TypeRefKind k, location_t loc)
{
  TypeRef *t = new TypeRef ();
  t->kind = k;
  t->loc = loc;
  return t;
}

const Attr *
find_attr (const Attrs &attrs, const char *name)
{
  for (auto &a : attrs)
    if (a.name == name)
      return &a;
  return nullptr;
}

namespace {

/* The type names declared in the file being parsed that do not start
   with a capital letter, as @[generated] modules allow.  */
static const std::set<std::string> *lower_type_names;

static bool
is_upper_name (const std::string &s)
{
  if (!s.empty () && s[0] >= 'A' && s[0] <= 'Z')
    return true;
  return lower_type_names && lower_type_names->count (s);
}

/* Whether E is written like a conversion to a type, Type(x): a call of
   a capitalized name, of a module's capitalized name, of a C type or of
   a primitive type, with one argument.  */

static bool
looks_like_cast (Expr *e)
{
  if (e->kind != E_CALL || !e->a || e->args.size () != 1)
    return false;
  Expr *c = e->a;
  if (c->kind == E_SELECTOR && c->a && c->a->kind == E_IDENT)
    return is_upper_name (c->name);
  if (c->kind != E_IDENT)
    return false;
  return is_upper_name (c->name) || is_builtin_type_name (c->name);
}

class Parser
{
public:
  Parser (const char *path, std::vector<Token> &toks, static_cond_fn ev)
    : path_ (path), toks_ (toks), pos_ (0), eval_cond_ (ev),
      no_struct_init_ (0), errors_ (0), fu_ (nullptr), in_unsafe_ (0),
      in_lock_ (0)
  {}

  FileUnit *parse_file_unit ();
  Expr *parse_expr_only ();

private:
  const char *path_;
  std::vector<Token> &toks_;
  size_t pos_;
  static_cond_fn eval_cond_;
  int no_struct_init_;
  int errors_;
  FileUnit *fu_;
  int in_unsafe_;
  int in_lock_;
  bool range_ok_ = false;
  /* The depth of array literals whose elements are being parsed.  */
  int array_lit_ = 0;
  /* Parsing the body of a function that returns a type, where
     `struct { x int }' is one.  */
  bool type_fn_ = false;
  /* Parsing the initializer of a constant, outside of its blocks.  */
  bool const_value_ = false;
  bool stmt_shl_ = false;
  /* The token at which the last unexpected token was reported.  */
  size_t last_unexpected_ = (size_t) -1;

  /* Token access.  */
  const Token &cur () const { return toks_[pos_]; }
  const Token &peek (size_t n = 1) const
  {
    size_t i = pos_ + n;
    return i < toks_.size () ? toks_[i] : toks_.back ();
  }
  TokKind kind () const { return cur ().kind; }
  TokKind peek_kind (size_t n = 1) const { return peek (n).kind; }
  location_t loc () const { return cur ().loc; }
  void next ()
  {
    if (pos_ + 1 < toks_.size ())
      pos_++;
  }
  bool at (TokKind k) const { return kind () == k; }
  bool accept (TokKind k)
  {
    if (at (k))
      {
	next ();
	return true;
      }
    return false;
  }
  bool expect (TokKind k);
  void error (location_t l, const char *msg, const char *arg = nullptr)
    ATTRIBUTE_GCC_DIAG (3, 0);
  void sync_to_line ();
  bool name_like () const
  {
    return at (T_NAME) || tok_is_keyword (kind ());
  }
  std::string take_name ();
  std::string take_c_name ();

  /* Declarations.  */
  void parse_top_level (std::vector<Decl *> &decls, bool in_comptime);
  void parse_attrs (Attrs &attrs);
  bool parse_old_style_attrs (Attrs &attrs);
  void parse_module_clause (Attrs &attrs);
  void parse_import ();
  FnDecl *parse_fn (Attrs attrs, bool is_pub);
  void parse_params (FnSig &sig, bool allow_unnamed);
  TypeRef *parse_return_type ();
  StructDecl *parse_struct (Attrs attrs, bool is_pub, bool is_union);
  void parse_struct_body (StructDecl *sd);
  EnumDecl *parse_enum (Attrs attrs, bool is_pub);
  void parse_enum_body (EnumDecl *ed);
  TypeDecl *parse_type_decl (Attrs attrs, bool is_pub);
  InterfaceDecl *parse_interface (Attrs attrs, bool is_pub);
  void parse_interface_body (InterfaceDecl *id);
  void parse_const (Attrs attrs, bool is_pub, std::vector<Decl *> &out);
  void parse_global (Attrs attrs, bool is_pub, std::vector<Decl *> &out);
  void parse_generic_params (std::vector<std::string> &names,
			     std::vector<TypeRef *> *constraints);
  bool eval_comptime_cond (Expr *cond);

  /* Types.  */
  bool type_start () const;
  TypeRef *parse_type ();
  TypeRef *parse_type_name ();

  /* Statements.  */
  Block *parse_block ();
  void parse_stmts_until_rbrace (std::vector<Stmt *> &out);
  Stmt *parse_stmt ();
  Stmt *parse_simple_stmt ();
  Stmt *parse_for ();
  Stmt *parse_comptime_stmt ();
  Stmt *parse_asm ();
  Stmt *parse_lock_stmt ();

  /* Expressions.  */
  Expr *parse_expr (int min_prec = 0);
  Expr *parse_unary ();
  Expr *parse_primary ();
  Expr *parse_postfix (Expr *e, bool stop_or = false);
  /* Parsing the operand of a prefix `<-`: `or`, `?` and `!` apply to the
     receive, not to the operand.  */
  bool recv_operand_ = false;
  Expr *parse_operand_after_name (Expr *e);
  Expr *parse_if_expr (bool is_comptime);
  Expr *parse_match_expr ();
  Expr *parse_match_pattern (MatchBranch &br);
  Expr *parse_comptime_match ();
  Expr *comptime_match_cond (Expr *subject, MatchBranch &br);
  void skip_braced ();
  TypeRef *parse_type_arg ();
  bool keyword_call_p () const;
  bool shared_name_p () const;
  bool shared_param_name_p () const;
  bool typed_fixed_lit_ahead ();
  Expr *parse_typed_fixed_lit ();
  Expr *parse_select_expr ();
  Expr *parse_fn_lit ();
  Expr *parse_lambda ();
  Expr *parse_struct_init (TypeRef *t, location_t l);
  Expr *parse_array_lit ();
  Expr *parse_map_lit (location_t l);
  void parse_call_args (Expr *call);
  Expr *parse_comptime_expr ();
  Expr *parse_string ();
  Expr *parse_or_block (Expr *e);
  bool looks_like_generic_args () const;
  bool looks_like_type_args_value () const;
  bool looks_like_struct_init () const;
  bool looks_like_for_in () const;
  bool definitely_type_at (size_t i) const;
  bool type_then_brace (size_t i) const;
  int infix_prec (TokKind k) const;
  TypeRef *expr_to_typeref (Expr *e);
};

void
Parser::error (location_t l, const char *msg, const char *arg)
{
  if (arg)
    error_at (l, msg, arg);
  else
    error_at (l, msg);
  errors_++;
}

bool
Parser::expect (TokKind k)
{
  if (accept (k))
    return true;
  if (at (T_EOF))
    error_at (loc (), "expected %qs before end of file", tok_kind_name (k));
  else if (at (T_NAME))
    error_at (loc (), "expected %qs, found name %qs", tok_kind_name (k),
	      cur ().val.c_str ());
  else
    error_at (loc (), "expected %qs, found %qs", tok_kind_name (k),
	      tok_kind_name (kind ()));
  errors_++;
  return false;
}

/* Skip tokens until the next line, for error recovery.  */

void
Parser::sync_to_line ()
{
  int depth = 0;
  next ();
  while (!at (T_EOF))
    {
      if (at (T_LBRACE))
	depth++;
      else if (at (T_RBRACE))
	{
	  if (depth == 0)
	    return;
	  depth--;
	}
      if (depth == 0 && cur ().nl_before)
	return;
      next ();
    }
}

std::string
Parser::take_name ()
{
  if (name_like ())
    {
      std::string s = cur ().val;
      next ();
      return s;
    }
  expect (T_NAME);
  return std::string ();
}

/* A name of C, whose `@` only keeps V from taking it for a keyword.  */

std::string
Parser::take_c_name ()
{
  std::string s = take_name ();
  return !s.empty () && s[0] == '@' ? s.substr (1) : s;
}

/* ---------------------------------------------------------------------
   Attributes.  */

void
Parser::parse_attrs (Attrs &attrs)
{
  /* Current token is @[.  */
  location_t start = loc ();
  next ();
  if (at (T_RBRACKET))
    error (start, "attributes cannot be empty");
  while (!at (T_RBRACKET) && !at (T_EOF))
    {
      Attr a;
      a.loc = loc ();
      a.file = fu_;
      if (accept (K_IF))
	{
	  a.name = "if";
	  a.cond = parse_expr ();
	  if (accept (T_QUESTION))
	    {
	      /* `@[if name ?]`: a custom -D flag.  */
	      Expr *q = new_expr (E_OR, a.cond->loc);
	      q->a = a.cond;
	      q->or_kind = OR_PROPAGATE_OPT;
	      a.cond = q;
	    }
	}
      else if (at (T_STRING))
	{
	  /* @['name'] - a string attribute.  */
	  a.name = cur ().val;
	  a.name_is_string = true;
	  a.quote = cur ().quote;
	  a.raw = cur ().str_kind == 'r';
	  next ();
	}
      else
	{
	  a.name = take_name ();
	  /* Dotted names such as `deprecated_after`.  */
	  while (at (T_DOT) && !cur ().nl_before)
	    {
	      next ();
	      a.name += "." + take_name ();
	    }
	  if (accept (T_COLON))
	    {
	      a.has_arg = true;
	      if (at (T_RBRACKET) || at (T_COLON) || at (T_LBRACKET))
		error (loc (), "an argument is expected after %<:%>");
	      if (at (T_STRING))
		{
		  a.arg = cur ().val;
		  a.arg_is_string = true;
		  a.quote = cur ().quote;
		  a.raw = cur ().str_kind == 'r';
		  next ();
		}
	      else
		{
		  /* Bare words, numbers, names.  */
		  std::string s;
		  while (!at (T_SEMI) && !at (T_RBRACKET) && !at (T_EOF))
		    {
		      if (!s.empty ())
			s += " ";
		      s += cur ().val.empty () ? tok_kind_name (kind ())
					       : cur ().val;
		      next ();
		    }
		  a.arg = s;
		}
	    }
	  else if (at (T_LPAREN))
	    {
	      /* Call-style attribute: name(arg) or name(k: v, ...), whose
		 arguments a schema binds; its argument is the first string
		 among them, as with the official compiler.  */
	      next ();
	      a.has_arg = true;
	      std::string s;
	      while (!at (T_EOF) && !at (T_RPAREN))
		{
		  AttrArg x;
		  if ((at (T_NAME) || tok_is_keyword (kind ()))
		      && peek_kind () == T_COLON)
		    {
		      x.key = cur ().val.empty () ? tok_kind_name (kind ())
						 : cur ().val;
		      next ();
		      next ();
		    }
		  x.loc = loc ();
		  if (at (T_STRING))
		    {
		      x.kind = 's';
		      x.text = cur ().val;
		      x.quote = cur ().quote;
		      x.raw = cur ().str_kind == 'r';
		      next ();
		    }
		  else if (at (T_DOT) && peek_kind () == T_NAME)
		    {
		      next ();
		      x.kind = 'e';
		      x.text = cur ().val;
		      next ();
		    }
		  else if (at (K_TRUE) || at (K_FALSE))
		    {
		      x.kind = 'b';
		      x.text = at (K_TRUE) ? "true" : "false";
		      next ();
		    }
		  else if (at (T_INT)
			   || (at (T_MINUS) && peek_kind () == T_INT))
		    {
		      x.kind = 'i';
		      if (accept (T_MINUS))
			x.text = "-";
		      x.text += cur ().val;
		      next ();
		    }
		  else
		    {
		      /* Anything else, by its text.  */
		      int depth = 0;
		      while (!at (T_EOF)
			     && (depth > 0 || (!at (T_COMMA) && !at (T_RPAREN))))
			{
			  if (at (T_LPAREN) || at (T_LBRACKET))
			    depth++;
			  else if (at (T_RPAREN) || at (T_RBRACKET))
			    depth--;
			  x.text += cur ().val.empty () ? tok_kind_name (kind ())
							: cur ().val;
			  next ();
			}
		    }
		  if (x.kind == 's' && s.empty ())
		    {
		      a.arg_is_string = true;
		      a.quote = x.quote;
		      a.raw = x.raw;
		      s = x.text;
		    }
		  if (!x.key.empty ())
		    a.named[x.key] = x.text;
		  a.args.push_back (x);
		  if (!accept (T_COMMA))
		    break;
		}
	      expect (T_RPAREN);
	      a.arg = s;
	      a.call_style = true;
	      /* `name()` has no argument.  */
	      a.has_arg = !a.args.empty ();
	    }
	}
      attrs.push_back (a);
      /* As with the official compiler, `deprecated(msg: m, after: d)` is
	 `deprecated: m` and `deprecated_after: d`.  */
      if (a.call_style && a.name == "deprecated" && a.named.count ("after"))
	{
	  Attr &d = attrs.back ();
	  if (d.named.count ("msg"))
	    d.arg = d.named["msg"];
	  d.call_style = false;
	  Attr after;
	  after.name = "deprecated_after";
	  after.arg = a.named.at ("after");
	  after.has_arg = true;
	  after.arg_is_string = true;
	  after.loc = a.loc;
	  attrs.push_back (after);
	}
      if (!accept (T_SEMI))
	break;
    }
  expect (T_RBRACKET);
}

/* Old style `[attr]` at the start of a line before a declaration.  */

bool
Parser::parse_old_style_attrs (Attrs &attrs)
{
  if (!at (T_LBRACKET) || !cur ().nl_before)
    return false;
  /* Make sure this is followed by a declaration keyword.  */
  size_t i = pos_ + 1;
  int depth = 1;
  while (i < toks_.size () && depth > 0)
    {
      if (toks_[i].kind == T_LBRACKET)
	depth++;
      else if (toks_[i].kind == T_RBRACKET)
	depth--;
      else if (toks_[i].kind == T_EOF)
	return false;
      i++;
    }
  if (i >= toks_.size ())
    return false;
  TokKind k = toks_[i].kind;
  if (!(k == K_FN || k == K_STRUCT || k == K_PUB || k == K_UNION
	|| k == K_ENUM || k == K_INTERFACE || k == K_TYPE || k == T_LBRACKET
	|| k == K_CONST || k == K_GLOBAL || k == T_ATTR_OPEN))
    return false;
  parse_attrs (attrs);
  return true;
}

/* ---------------------------------------------------------------------
   Top level.  */

/* Make the pseudo variables @MOD and @OS in the compile-time condition E
   the strings that they stand for.  */

static void
fold_at_names (Expr *e, const std::string &mod)
{
  if (!e)
    return;
  if (e->kind == E_AT && (e->name == "MOD" || e->name == "OS"))
    {
      e->name = e->name == "MOD" ? (mod.empty () ? "main" : mod)
				 : target_os_name ();
      e->kind = E_STRING;
      return;
    }
  fold_at_names (e->a, mod);
  fold_at_names (e->b, mod);
  for (Expr *x : e->args)
    fold_at_names (x, mod);
}

bool
Parser::eval_comptime_cond (Expr *cond)
{
  fold_at_names (cond, fu_ ? fu_->module_name : std::string ());
  return eval_cond_ ? eval_cond_ (cond) : false;
}

void
Parser::parse_module_clause (Attrs &attrs)
{
  location_t l = loc ();
  next ();
  std::string name = take_name ();
  while (at (T_DOT) && !cur ().nl_before)
    {
      next ();
      name += "." + take_name ();
    }
  if (name.find ('@') != std::string::npos)
    error (l, "module names cannot use %<@%> escapes");
  if (!fu_->module_name.empty ())
    error (l, "module declared twice");
  fu_->module_name = name;
  fu_->module_loc = l;
  fu_->module_attrs = attrs;
  attrs.clear ();
}

void
Parser::parse_import ()
{
  ImportDecl imp;
  imp.loc = loc ();
  next ();
  imp.path = take_name ();
  while (at (T_DOT) && !cur ().nl_before)
    {
      next ();
      imp.path += "." + take_name ();
    }
  if (imp.path.find ('@') != std::string::npos)
    error (imp.loc, "module names cannot use %<@%> escapes");
  size_t dot = imp.path.rfind ('.');
  imp.alias = dot == std::string::npos ? imp.path : imp.path.substr (dot + 1);
  if (accept (K_AS))
    imp.alias = take_name ();
  if (at (T_LBRACE) && !cur ().nl_before)
    {
      next ();
      while (!at (T_RBRACE) && !at (T_EOF))
	{
	  imp.symbols.push_back (take_name ());
	  if (!accept (T_COMMA))
	    break;
	}
      expect (T_RBRACE);
    }
  fu_->imports.push_back (imp);
}

void
Parser::parse_top_level (std::vector<Decl *> &decls, bool in_comptime)
{
  Attrs attrs;
  while (!at (T_EOF))
    {
      if (in_comptime && at (T_RBRACE))
	return;
      if (at (T_ATTR_OPEN))
	{
	  parse_attrs (attrs);
	  continue;
	}
      if (parse_old_style_attrs (attrs))
	continue;
      if (accept (T_SEMI))
	continue;
      bool is_pub = false;
      location_t start = loc ();
      if (at (K_PUB))
	{
	  is_pub = true;
	  next ();
	}
      switch (kind ())
	{
	case K_MODULE:
	  parse_module_clause (attrs);
	  continue;
	case K_IMPORT:
	  parse_import ();
	  continue;
	case K_FN:
	  /* `fn (` at top level could also be an anonymous function called
	     in script mode, but V does not allow that; treat it as a
	     method declaration.  */
	  {
	    FnDecl *fd = parse_fn (attrs, is_pub);
	    if (fd)
	      decls.push_back (fd);
	    attrs.clear ();
	    continue;
	  }
	case K_STRUCT:
	case K_UNION:
	  {
	    bool is_union = at (K_UNION);
	    StructDecl *sd = parse_struct (attrs, is_pub, is_union);
	    if (sd)
	      decls.push_back (sd);
	    attrs.clear ();
	    continue;
	  }
	case K_ENUM:
	  decls.push_back (parse_enum (attrs, is_pub));
	  attrs.clear ();
	  continue;
	case K_TYPE:
	  decls.push_back (parse_type_decl (attrs, is_pub));
	  attrs.clear ();
	  continue;
	case K_INTERFACE:
	  decls.push_back (parse_interface (attrs, is_pub));
	  attrs.clear ();
	  continue;
	case K_CONST:
	  parse_const (attrs, is_pub, decls);
	  attrs.clear ();
	  continue;
	case K_GLOBAL:
	  parse_global (attrs, is_pub, decls);
	  attrs.clear ();
	  continue;
	case T_HASH_LINE:
	  {
	    std::string text = cur ().val;
	    std::string word = text.substr (0, text.find_first_of (" \t"));
	    error_at (loc (),
		      "%<#%s%> is not supported: gvc compiles V directly and "
		      "has no C compiler behind it; declare C functions and "
		      "types in V (%<fn C.name(...)%>, %<struct C.Name {...}%>)"
		      " and pass libraries to the linker instead",
		      word.c_str ());
	    errors_++;
	    next ();
	    continue;
	  }
	case T_DOLLAR:
	  if (peek_kind () == K_MATCH)
	    {
	      /* Top-level $match: evaluate each branch now.  */
	      next (); /* $ */
	      next (); /* match */
	      no_struct_init_++;
	      Expr *subject = parse_expr ();
	      no_struct_init_--;
	      expect (T_LBRACE);
	      bool taken = false;
	      while (!at (T_RBRACE) && !at (T_EOF))
		{
		  if (accept (T_SEMI) || accept (T_COMMA))
		    continue;
		  MatchBranch br;
		  br.loc = loc ();
		  bool c;
		  if (at (T_DOLLAR) && peek_kind () == K_ELSE)
		    {
		      next ();
		      next ();
		      c = !taken;
		    }
		  else
		    {
		      while (true)
			{
			  br.patterns.push_back (parse_match_pattern (br));
			  if (!accept (T_COMMA))
			    break;
			}
		      c = !taken
			  && eval_comptime_cond (comptime_match_cond (subject, br));
		    }
		  expect (T_LBRACE);
		  if (c)
		    {
		      parse_top_level (decls, true);
		      taken = true;
		    }
		  else
		    skip_braced ();
		  expect (T_RBRACE);
		}
	      expect (T_RBRACE);
	      continue;
	    }
	  if (peek_kind () == K_IF)
	    {
	      /* Top-level $if: evaluate now.  */
	      bool taken = false;
	      while (true)
		{
		  next (); /* $ */
		  next (); /* if */
		  no_struct_init_++;
		  Expr *cond = parse_expr ();
		  if (accept (T_QUESTION))
		    {
		      Expr *q = new_expr (E_OR, cond->loc);
		      q->a = cond;
		      q->or_kind = OR_PROPAGATE_OPT;
		      cond = q;
		    }
		  no_struct_init_--;
		  bool c = !taken && eval_comptime_cond (cond);
		  expect (T_LBRACE);
		  if (c)
		    {
		      parse_top_level (decls, true);
		      taken = true;
		    }
		  else
		    {
		      /* Skip the block.  */
		      int depth = 1;
		      while (!at (T_EOF) && depth > 0)
			{
			  if (at (T_LBRACE))
			    depth++;
			  else if (at (T_RBRACE))
			    {
			      depth--;
			      if (depth == 0)
				break;
			    }
			  next ();
			}
		    }
		  expect (T_RBRACE);
		  if (at (T_DOLLAR) && peek_kind () == K_ELSE)
		    {
		      next ();
		      next ();
		      if (at (T_DOLLAR) && peek_kind () == K_IF)
			continue;
		      expect (T_LBRACE);
		      if (!taken)
			parse_top_level (decls, true);
		      else
			{
			  int depth = 1;
			  while (!at (T_EOF) && depth > 0)
			    {
			      if (at (T_LBRACE))
				depth++;
			      else if (at (T_RBRACE))
				{
				  depth--;
				  if (depth == 0)
				    break;
				}
			      next ();
			    }
			}
		      expect (T_RBRACE);
		    }
		  break;
		}
	      continue;
	    }
	  /* Fall through: $compile_error etc. as statements.  */
	  /* FALLTHRU */
	default:
	  if (is_pub)
	    error (start, "unexpected 'pub'");
	  {
	    Stmt *s = parse_stmt ();
	    /* `$comptime(validate())` at module scope runs during
	       compilation only: it does not start a script.  */
	    if (s && s->kind == S_EXPR && s->expr
		&& s->expr->kind == E_COMPTIME_CALL
		&& s->expr->name == "comptime")
	      fu_->comptime_stmts.push_back (s);
	    else if (s)
	      fu_->script.push_back (s);
	  }
	  attrs.clear ();
	  continue;
	}
    }
}

void
Parser::parse_generic_params (std::vector<std::string> &names,
			      std::vector<TypeRef *> *constraints)
{
  /* Current token is [.  */
  next ();
  while (!at (T_RBRACKET) && !at (T_EOF))
    {
      names.push_back (take_name ());
      TypeRef *c = nullptr;
      if (!at (T_COMMA) && !at (T_RBRACKET))
	c = parse_type ();
      if (constraints)
	constraints->push_back (c);
      if (!accept (T_COMMA))
	break;
    }
  expect (T_RBRACKET);
}

FnDecl *
Parser::parse_fn (Attrs attrs, bool is_pub)
{
  FnDecl *fd = new FnDecl ();
  fd->loc = loc ();
  fd->attrs = attrs;
  fd->is_pub = is_pub;
  fd->file = fu_;
  next (); /* fn */

  /* Receiver.  */
  if (at (T_LPAREN))
    {
      next ();
      fd->is_method = true;
      Param &r = fd->receiver;
      r.loc = loc ();
      if (accept (K_MUT))
	r.is_mut = true;
      else if (accept (K_SHARED))
	r.is_shared = true;
      r.name = take_name ();
      r.type = parse_type ();
      expect (T_RPAREN);
    }

  fd->loc = loc ();
  /* Operator methods.  */
  switch (kind ())
    {
    case T_PLUS: case T_MINUS: case T_STAR: case T_SLASH: case T_PERCENT:
    case T_POW: case T_LT: case T_GT: case T_LE: case T_GE: case T_EQ:
    case T_NE: case T_AMP: case T_PIPE: case T_CARET: case T_SHL:
    case T_SHR:
      fd->name = tok_kind_name (kind ());
      fd->is_operator = true;
      next ();
      break;
    case T_LBRACKET:
      /* [] or []= */
      next ();
      expect (T_RBRACKET);
      fd->is_operator = true;
      if (accept (T_ASSIGN))
	fd->name = "[]=";
      else
	fd->name = "[]";
      break;
    default:
      {
	std::string n = take_name ();
	if (n == "C" && at (T_DOT))
	  {
	    next ();
	    fd->is_c = true;
	    n = take_c_name ();
	    while (at (T_DOT))
	      {
		next ();
		n += "." + take_name ();
	      }
	  }
	else if (n == "JS" && at (T_DOT))
	  {
	    next ();
	    n = "JS." + take_name ();
	  }
	else if (at (T_DOT) && !fd->is_method)
	  {
	    /* Static type method: fn Type.name ().  */
	    fd->static_type = n;
	    next ();
	    n = take_name ();
	  }
	else if (at (T_LBRACKET) && !fd->is_method && is_upper_name (n)
		 && peek_kind (2) == T_RBRACKET && peek_kind (3) == T_DOT)
	  {
	    /* fn Type[T].name () */
	    next ();
	    fd->static_type_args.push_back (parse_type ());
	    expect (T_RBRACKET);
	    fd->static_type = n;
	    expect (T_DOT);
	    n = take_name ();
	  }
	fd->name = n;
      }
    }
  fd->name.shrink_to_fit ();

  if (at (T_LBRACKET))
    parse_generic_params (fd->generic_params, &fd->generic_constraints);

  parse_params (fd->sig, fd->is_c || true);
  fd->sig.ret = parse_return_type ();

  if (at (T_LBRACE) && !(fd->is_c && cur ().nl_before))
    {
      type_fn_ = fd->sig.ret && fd->sig.ret->kind == TR_TYPE;
      fd->body = parse_block ();
      type_fn_ = false;
    }
  return fd;
}

void
Parser::parse_params (FnSig &sig, bool allow_unnamed)
{
  (void) allow_unnamed;
  if (!expect (T_LPAREN))
    return;
  /* First pass: parse items as (name?, type).  */
  struct Item
  {
    Param p;
    bool named;
    std::string bare;	/* A lone lowercase name, maybe a grouped name.  */
  };
  std::vector<Item> items;
  while (!at (T_RPAREN) && !at (T_EOF))
    {
      Item it;
      it.named = false;
      it.p.loc = loc ();
      if (shared_param_name_p ())
	toks_[pos_].kind = T_NAME;
      if (accept (K_MUT))
	it.p.is_mut = true;
      else if (accept (K_SHARED))
	it.p.is_shared = true;
      if (at (T_ELLIPSIS))
	{
	  next ();
	  if (at (T_RPAREN))
	    {
	      /* C variadic `...`.  */
	      sig.c_variadic = true;
	      break;
	    }
	  it.p.type = parse_type ();
	  it.p.is_variadic = true;
	  if (it.p.type && it.p.type->kind == TR_NAME
	      && it.p.type->name == "voidptr" && it.p.type->mod.empty ())
	    sig.c_variadic = true;
	}
      else if (at (T_NAME) && !is_upper_name (cur ().val)
	       && (!is_builtin_type_name (cur ().val)
		   /* Deprecated type names that name variables, as with the
		      official compiler: `fn f(byte, other u8)`.  */
		   || cur ().val == "byte" || cur ().val == "isize"
		   || cur ().val == "usize")
	       && peek_kind () != T_DOT
	       && (peek_kind () == T_COMMA || peek_kind () == T_RPAREN)
	       && !peek ().nl_before)
	{
	  /* A lone lowercase name: grouped parameter name.  */
	  it.bare = cur ().val;
	  next ();
	}
      else if (name_like () && peek_kind () != T_DOT
	       && peek_kind () != T_COMMA && peek_kind () != T_RPAREN
	       && !(peek_kind () == T_LBRACKET && is_upper_name (cur ().val))
	       /* `chan T` and `thread T` are types, as with the official
		  compiler, not parameters `chan` and `thread`.  */
	       && !(at (T_NAME) && (cur ().val == "chan"
				    || cur ().val == "thread"))
	       /* `map[K]V`, written together, is a map type, as with the
		  official compiler, not a parameter `map` of `[K]V`.  */
	       && !(at (T_NAME) && cur ().val == "map"
		    && peek_kind () == T_LBRACKET
		    && LOCATION_LINE (peek ().loc) == LOCATION_LINE (loc ())
		    && (size_t) LOCATION_COLUMN (peek ().loc)
		       == (size_t) LOCATION_COLUMN (loc ()) + 3)
	       && !(at (T_NAME) && is_builtin_type_name (cur ().val)
		    && peek ().nl_before)
	       && !peek ().nl_before
	       && !(at (K_FN) || at (K_SHARED) || at (K_ATOMIC)))
	{
	  it.named = true;
	  it.p.name = cur ().val;
	  next ();
	  if (at (T_ELLIPSIS))
	    {
	      next ();
	      it.p.is_variadic = true;
	      it.p.type = parse_type ();
	      /* C variadic `name ...voidptr`, as unnamed above.  */
	      if (it.p.type && it.p.type->kind == TR_NAME
		  && it.p.type->name == "voidptr" && it.p.type->mod.empty ())
		sig.c_variadic = true;
	    }
	  else
	    it.p.type = parse_type ();
	}
      else
	it.p.type = parse_type ();
      items.push_back (it);
      if (!accept (T_COMMA))
	{
	  /* Commas are optional between parameters on separate lines.  */
	  if (!cur ().nl_before || at (T_RPAREN))
	    break;
	}
    }
  expect (T_RPAREN);

  bool any_named = false;
  for (auto &it : items)
    if (it.named)
      any_named = true;
  /* Resolve grouped names: `a, b int`.  */
  for (size_t i = 0; i < items.size (); i++)
    {
      Item &it = items[i];
      if (!it.bare.empty ())
	{
	  if (any_named)
	    {
	      /* Find the type of the next named item.  */
	      size_t j = i + 1;
	      while (j < items.size () && !items[j].named)
		j++;
	      it.p.name = it.bare;
	      if (j < items.size ())
		it.p.type = items[j].p.type;
	      else
		{
		  error (it.p.loc, "missing type for parameter %qs",
			 it.bare.c_str ());
		  it.p.type = new_typeref (TR_NAME, it.p.loc);
		  it.p.type->name = "int";
		}
	    }
	  else
	    {
	      it.p.type = new_typeref (TR_NAME, it.p.loc);
	      it.p.type->name = it.bare;
	    }
	}
      sig.params.push_back (it.p);
    }
}

TypeRef *
Parser::parse_return_type ()
{
  if (at (T_LBRACE) || at (T_EOF) || cur ().nl_before)
    {
      /* `fn f() ?` / `fn f() !` with nothing after: still on the same
	 line though.  */
      return nullptr;
    }
  if (at (T_QUESTION) || at (T_NOT))
    {
      bool opt = at (T_QUESTION);
      location_t l = loc ();
      next ();
      TypeRef *t = new_typeref (opt ? TR_OPTION : TR_RESULT, l);
      if (!at (T_LBRACE) && !cur ().nl_before && !at (T_EOF)
	  && !at (T_RPAREN) && !at (T_COMMA) && type_start ())
	t->elem = parse_type ();
      return t;
    }
  /* `fn f() type', a function that returns a type.  */
  if (at (K_TYPE))
    {
      TypeRef *t = new_typeref (TR_TYPE, loc ());
      next ();
      return t;
    }
  if (!type_start ())
    return nullptr;
  return parse_type ();
}

StructDecl *
Parser::parse_struct (Attrs attrs, bool is_pub, bool is_union)
{
  StructDecl *sd = new StructDecl ();
  sd->is_union = is_union;
  sd->attrs = attrs;
  sd->is_pub = is_pub;
  sd->file = fu_;
  next (); /* struct / union */
  sd->loc = loc ();
  std::string n = take_name ();
  if (n == "C" && at (T_DOT))
    {
      next ();
      sd->is_c = true;
      n = take_c_name ();
    }
  sd->name = n;
  if (at (T_LBRACKET))
    parse_generic_params (sd->generic_params, nullptr);
  if (at (T_NAME) && cur ().val == "implements")
    {
      next ();
      while (true)
	{
	  sd->implements.push_back (parse_type ());
	  if (!accept (T_COMMA))
	    break;
	}
    }
  if (!at (T_LBRACE))
    {
      /* Opaque C struct declaration without a body.  */
      if (sd->is_c)
	return sd;
    }
  parse_struct_body (sd);
  return sd;
}

void
Parser::parse_struct_body (StructDecl *sd)
{
  expect (T_LBRACE);
  bool sec_pub = false, sec_mut = false, sec_global = false;
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI) || accept (T_COMMA))
	continue;
      /* Section labels.  */
      if (at (K_PUB) && peek_kind () == T_COLON)
	{
	  next ();
	  next ();
	  sec_pub = true;
	  sec_mut = false;
	  sec_global = false;
	  continue;
	}
      if (at (K_PUB) && peek_kind () == K_MUT && peek_kind (2) == T_COLON)
	{
	  next ();
	  next ();
	  next ();
	  sec_pub = true;
	  sec_mut = true;
	  sec_global = false;
	  continue;
	}
      if (at (K_MUT) && peek_kind () == T_COLON)
	{
	  next ();
	  next ();
	  sec_pub = false;
	  sec_mut = true;
	  sec_global = false;
	  continue;
	}
      if (at (K_GLOBAL) && peek_kind () == T_COLON)
	{
	  next ();
	  next ();
	  sec_pub = true;
	  sec_mut = true;
	  sec_global = true;
	  continue;
	}
      if (at (T_DOLLAR) && peek_kind () == K_IF)
	{
	  /* Conditional fields.  */
	  next ();
	  next ();
	  no_struct_init_++;
	  Expr *cond = parse_expr ();
	  if (accept (T_QUESTION))
	    {
	      Expr *q = new_expr (E_OR, cond->loc);
	      q->a = cond;
	      q->or_kind = OR_PROPAGATE_OPT;
	      cond = q;
	    }
	  no_struct_init_--;
	  bool c = eval_comptime_cond (cond);
	  StructDecl tmp;
	  parse_struct_body (&tmp);
	  bool taken = c;
	  if (c)
	    for (auto &f : tmp.fields)
	      sd->fields.push_back (f);
	  while (at (T_DOLLAR) && peek_kind () == K_ELSE)
	    {
	      next ();
	      next ();
	      bool c2 = true;
	      if (at (T_DOLLAR) && peek_kind () == K_IF)
		{
		  next ();
		  next ();
		  no_struct_init_++;
		  Expr *cond2 = parse_expr ();
		  if (accept (T_QUESTION))
		    {
		      Expr *q = new_expr (E_OR, cond2->loc);
		      q->a = cond2;
		      q->or_kind = OR_PROPAGATE_OPT;
		      cond2 = q;
		    }
		  no_struct_init_--;
		  c2 = eval_comptime_cond (cond2);
		}
	      StructDecl tmp2;
	      parse_struct_body (&tmp2);
	      if (!taken && c2)
		{
		  for (auto &f : tmp2.fields)
		    sd->fields.push_back (f);
		  taken = true;
		}
	    }
	  continue;
	}
      FieldDecl f;
      f.loc = loc ();
      f.is_pub = sec_pub;
      f.is_mut = sec_mut;
      f.is_global = sec_global;
      /* Inline modifiers; not before a map type, `map[K]V`, which is the
	 type of a field of the modifier's name, as with the official
	 compiler.  */
      auto map_type_at = [&] (size_t i) {
	if (pos_ + i + 1 >= toks_.size ())
	  return false;
	const Token &m = toks_[pos_ + i], &b = toks_[pos_ + i + 1];
	return m.kind == T_NAME && m.val == "map" && b.kind == T_LBRACKET
	       && LOCATION_LINE (b.loc) == LOCATION_LINE (m.loc)
	       && (size_t) LOCATION_COLUMN (b.loc)
		  == (size_t) LOCATION_COLUMN (m.loc) + 3;
      };
      /* Nor where what follows the word before token I, counted from it, is
	 a whole type, `volatile u8`, `pub int = 3`, of a field that the word
	 names.  */
      auto type_ends = [&] (size_t i) {
	TokKind k = peek_kind (i);
	return peek (i).nl_before || k == T_ASSIGN || k == T_ATTR_OPEN
	       || k == T_RBRACE || k == T_SEMI || k == T_DOT;
      };
      if (at (K_PUB) && peek_kind () == K_MUT
	  && (peek_kind (2) == T_NAME || tok_is_keyword (peek_kind (2)))
	  && !peek (2).nl_before && !type_ends (3) && !map_type_at (2))
	{
	  next ();
	  next ();
	  f.is_pub = true;
	  f.is_mut = true;
	}
      else if (at (K_PUB) && (peek_kind () == T_NAME
			      || (tok_is_keyword (peek_kind ())
				  && (peek_kind () != K_MUT || map_type_at (2))))
	       && !type_ends (2) && !map_type_at (1))
	{
	  next ();
	  f.is_pub = true;
	}
      else if (at (K_MUT) && (peek_kind () == T_NAME
			      || tok_is_keyword (peek_kind ()))
	       && !type_ends (2) && !map_type_at (1))
	{
	  next ();
	  f.is_mut = true;
	}
      /* volatile name type: accesses to the field, or through it when it
	 is a pointer, are volatile.  */
      if (at (K_VOLATILE) && (peek_kind () == T_NAME
			      || tok_is_keyword (peek_kind ()))
	  && !peek ().nl_before && !type_ends (2) && !map_type_at (1))
	{
	  next ();
	  f.is_volatile = true;
	}
      /* Embedded struct of another module: mod.Type alone on a line, or
	 with a default value, `mod.Type = mod.Type{...}`, with type
	 arguments too, `mod.Box[int]`.  */
      auto ends_embed = [&] (size_t i) {
	if (i < toks_.size () && toks_[i].kind == T_LBRACKET
	    && !toks_[i].nl_before)
	  {
	    int depth = 0;
	    do
	      {
		if (toks_[i].kind == T_LBRACKET)
		  depth++;
		else if (toks_[i].kind == T_RBRACKET)
		  depth--;
		else if (toks_[i].kind == T_EOF)
		  return false;
		i++;
	      }
	    while (depth > 0 && i < toks_.size ());
	  }
	return i < toks_.size () && (toks_[i].nl_before
				     || toks_[i].kind == T_RBRACE
				     || toks_[i].kind == T_ASSIGN);
      };
      /* As with the official compiler, only before the other fields, and
	 not in a struct of C.  */
      auto embed_place = [&] (location_t l) {
	bool late = sec_pub || sec_mut || sec_global;
	for (auto &o : sd->fields)
	  late |= !o.is_embed;
	if (sd->is_c)
	  error (l, "a struct of C cannot embed others");
	else if (late)
	  error (l, "struct embedding must be declared at the beginning of "
		 "the struct body");
      };
      if (at (T_NAME) && !is_upper_name (cur ().val) && peek_kind () == T_DOT
	  && peek_kind (2) == T_NAME && is_upper_name (peek (2).val)
	  && ends_embed (pos_ + 3))
	{
	  f.type = parse_type ();
	  f.is_embed = true;
	  embed_place (f.loc);
	  f.name = f.type->name;
	  f.is_pub = true;
	  f.is_mut = true;
	  if (accept (T_ASSIGN))
	    f.def = parse_expr ();
	  sd->fields.push_back (f);
	  continue;
	}
      /* An embedded reference to a struct, `&Type` alone on its line,
	 which is named as the struct, as with the official compiler.  */
      if (at (T_AMP) && peek_kind () == T_NAME && is_upper_name (peek ().val)
	  && !peek ().nl_before && ends_embed (pos_ + 2))
	{
	  f.type = parse_type ();
	  f.is_embed = true;
	  embed_place (f.loc);
	  f.name = f.type->elem ? f.type->elem->name : f.type->name;
	  f.is_pub = true;
	  f.is_mut = true;
	  sd->fields.push_back (f);
	  continue;
	}
      /* Embedded struct: a type name alone on its line, or with a default
	 value, `Type = Type{...}`.  */
      if (at (T_NAME) && is_upper_name (cur ().val)
	  && (peek ().nl_before || peek_kind () == T_RBRACE
	      || (peek_kind () == T_ASSIGN && !peek ().nl_before)
	      || (peek_kind () == T_DOT && peek_kind (2) == T_NAME
		  && is_upper_name (peek (2).val)
		  && (peek (3).nl_before || peek_kind (3) == T_RBRACE))
	      || (peek_kind () == T_LBRACKET)))
	{
	  bool is_embed = true;
	  if (peek_kind () == T_LBRACKET)
	    {
	      /* Generic embed Foo[T] on its own line.  */
	      size_t i = pos_ + 1;
	      int depth = 0;
	      do
		{
		  if (toks_[i].kind == T_LBRACKET)
		    depth++;
		  else if (toks_[i].kind == T_RBRACKET)
		    depth--;
		  i++;
		}
	      while (depth > 0 && i < toks_.size ());
	      is_embed = i < toks_.size () && (toks_[i].nl_before
					       || toks_[i].kind == T_RBRACE
					       || toks_[i].kind == T_ASSIGN);
	    }
	  if (is_embed)
	    {
	      f.type = parse_type ();
	      f.is_embed = true;
	      embed_place (f.loc);
	      f.name = f.type->name;
	      f.is_pub = true;
	      f.is_mut = true;
	      if (accept (T_ASSIGN))
		f.def = parse_expr ();
	      if (at (T_ATTR_OPEN) && !cur ().nl_before)
		parse_attrs (f.attrs);
	      sd->fields.push_back (f);
	      continue;
	    }
	}
      f.name = take_name ();
      /* Comma separated field names sharing one type.  */
      std::vector<std::string> extra;
      while (at (T_COMMA) && peek_kind () == T_NAME)
	{
	  next ();
	  extra.push_back (take_name ());
	}
      /* As the official compiler has it.  */
      if (at (T_AMP) && peek_kind () == T_LBRACKET
	  && peek_kind (2) == T_RBRACKET)
	error (peek ().loc, "V arrays are already references behind the "
	       "scenes, there is no need to use a reference to an array (e.g. "
	       "use '[]string' instead of '&[]string')");
      f.type = parse_type ();
      if (accept (T_ASSIGN))
	f.def = parse_expr ();
      if (at (T_ATTR_OPEN) && !cur ().nl_before)
	parse_attrs (f.attrs);
      else if (at (T_LBRACKET) && !cur ().nl_before)
	parse_attrs (f.attrs);
      sd->fields.push_back (f);
      for (auto &n : extra)
	{
	  FieldDecl g = f;
	  g.name = n;
	  sd->fields.push_back (g);
	}
    }
  expect (T_RBRACE);
}

EnumDecl *
Parser::parse_enum (Attrs attrs, bool is_pub)
{
  EnumDecl *ed = new EnumDecl ();
  ed->attrs = attrs;
  ed->is_pub = is_pub;
  ed->file = fu_;
  next ();
  ed->loc = loc ();
  ed->name = take_name ();
  if (accept (K_AS))
    ed->base = parse_type ();
  parse_enum_body (ed);
  return ed;
}

void
Parser::parse_enum_body (EnumDecl *ed)
{
  expect (T_LBRACE);
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_COMMA) || accept (T_SEMI))
	continue;
      if (at (T_DOLLAR) && peek_kind () == K_IF)
	{
	  next ();
	  next ();
	  no_struct_init_++;
	  Expr *cond = parse_expr ();
	  if (accept (T_QUESTION))
	    {
	      Expr *q = new_expr (E_OR, cond->loc);
	      q->a = cond;
	      q->or_kind = OR_PROPAGATE_OPT;
	      cond = q;
	    }
	  no_struct_init_--;
	  bool c = eval_comptime_cond (cond);
	  EnumDecl tmp;
	  parse_enum_body (&tmp);
	  if (c)
	    for (auto &f : tmp.fields)
	      ed->fields.push_back (f);
	  bool taken = c;
	  while (at (T_DOLLAR) && peek_kind () == K_ELSE)
	    {
	      next ();
	      next ();
	      EnumDecl tmp2;
	      parse_enum_body (&tmp2);
	      if (!taken)
		for (auto &f : tmp2.fields)
		  ed->fields.push_back (f);
	      taken = true;
	    }
	  continue;
	}
      EnumField f;
      /* As for the fields of structs, attributes may come first.  */
      if (at (T_ATTR_OPEN))
	parse_attrs (f.attrs);
      f.loc = loc ();
      size_t before = pos_;
      f.name = take_name ();
      if (pos_ == before)
	{
	  next ();
	  continue;
	}
      f.escaped = !f.name.empty () && f.name[0] == '@';
      if (f.escaped)
	f.name.erase (0, 1);
      /* As with the official compiler, `none` and `@none` are two names.  */
      for (auto &o : ed->fields)
	if (o.name == f.name && o.escaped == f.escaped)
	  {
	    error_at (f.loc, "duplicate enum field name %qs",
		      f.name.c_str ());
	    break;
	  }
      if (accept (T_ASSIGN))
	f.value = parse_expr ();
      if (at (T_ATTR_OPEN) && !cur ().nl_before)
	parse_attrs (f.attrs);
      ed->fields.push_back (f);
    }
  expect (T_RBRACE);
}

TypeDecl *
Parser::parse_type_decl (Attrs attrs, bool is_pub)
{
  TypeDecl *td = new TypeDecl ();
  td->attrs = attrs;
  td->is_pub = is_pub;
  td->file = fu_;
  next ();
  td->loc = loc ();
  std::string n = take_name ();
  if (n == "C" && at (T_DOT))
    {
      next ();
      td->is_c = true;
      n = take_c_name ();
    }
  td->name = n;
  if (at (T_LBRACKET))
    parse_generic_params (td->generic_params, nullptr);
  expect (T_ASSIGN);
  bool named = false;
  while (true)
    {
      /* Named variant: Name(Type) or Name alone when another variant
	 is named.  */
      if (at (T_NAME) && is_upper_name (cur ().val)
	  && peek_kind () == T_LPAREN && !peek ().nl_before)
	{
	  std::string vn = cur ().val;
	  next ();
	  next ();
	  td->variant_names.push_back (vn);
	  td->variants.push_back (parse_type ());
	  expect (T_RPAREN);
	  named = true;
	}
      else
	{
	  TypeRef *t = parse_type ();
	  td->variant_names.push_back (t->kind == TR_NAME && t->mod.empty ()
				       && t->args.empty () ? t->name : "");
	  td->variants.push_back (t);
	}
      if (at (T_PIPE))
	{
	  next ();
	  continue;
	}
      break;
    }
  if (td->variants.size () > 1)
    td->is_sum = true;
  if (named)
    {
      /* Bare names in a named sum are payload-less variants.  */
      for (size_t i = 0; i < td->variants.size (); i++)
	{
	  TypeRef *t = td->variants[i];
	  if (t && t->kind == TR_NAME && t->name == td->variant_names[i]
	      && t->mod.empty ())
	    td->variants[i] = nullptr;
	}
      td->is_sum = true;
    }
  else
    td->variant_names.clear ();
  return td;
}

InterfaceDecl *
Parser::parse_interface (Attrs attrs, bool is_pub)
{
  InterfaceDecl *id = new InterfaceDecl ();
  id->attrs = attrs;
  id->is_pub = is_pub;
  id->file = fu_;
  next ();
  id->loc = loc ();
  id->name = take_name ();
  if (id->name == "C" && at (T_DOT))
    {
      next ();
      id->name = take_name ();
    }
  if (at (T_LBRACKET))
    parse_generic_params (id->generic_params, nullptr);
  parse_interface_body (id);
  return id;
}

void
Parser::parse_interface_body (InterfaceDecl *id)
{
  expect (T_LBRACE);
  bool sec_mut = false;
  /* The attributes of the next member.  */
  Attrs attrs;
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI) || accept (T_COMMA))
	continue;
      if (at (K_MUT) && peek_kind () == T_COLON)
	{
	  next ();
	  next ();
	  sec_mut = true;
	  continue;
	}
      if (at (K_PUB) && peek_kind () == K_MUT && peek_kind (2) == T_COLON)
	{
	  next ();
	  next ();
	  next ();
	  sec_mut = true;
	  continue;
	}
      if (at (K_PUB) && peek_kind () == T_COLON)
	{
	  next ();
	  next ();
	  continue;
	}
      if (at (T_ATTR_OPEN))
	{
	  parse_attrs (attrs);
	  continue;
	}
      location_t l = loc ();
      Attrs member_attrs = attrs;
      attrs = Attrs ();
      /* Embedded interface, of this module or another one.  */
      bool qualified_embed
	= at (T_NAME) && !is_upper_name (cur ().val) && peek_kind () == T_DOT
	  && peek_kind (2) == T_NAME && pos_ + 3 < toks_.size ()
	  && is_upper_name (toks_[pos_ + 2].val)
	  && (toks_[pos_ + 3].nl_before || toks_[pos_ + 3].kind == T_RBRACE);
      if (qualified_embed
	  || (at (T_NAME) && is_upper_name (cur ().val)
	      && (peek ().nl_before || peek_kind () == T_RBRACE
		  || peek_kind () == T_DOT)))
	{
	  id->embeds.push_back (parse_type ());
	  continue;
	}
      std::string n = take_name ();
      bool is_method = at (T_LPAREN);
      if (at (T_LBRACKET))
	{
	  size_t i = pos_ + 1;
	  int depth = 1;
	  while (i < toks_.size () && depth > 0)
	    {
	      if (toks_[i].kind == T_LBRACKET)
		depth++;
	      else if (toks_[i].kind == T_RBRACKET)
		depth--;
	      i++;
	    }
	  is_method = i < toks_.size () && toks_[i].kind == T_LPAREN;
	}
      if (is_method)
	{
	  FnDecl *m = new FnDecl ();
	  m->loc = l;
	  m->name = n;
	  m->attrs = member_attrs;
	  m->is_interface_method = true;
	  m->iface_mut = sec_mut;
	  m->file = fu_;
	  if (at (T_LBRACKET))
	    parse_generic_params (m->generic_params, &m->generic_constraints);
	  parse_params (m->sig, true);
	  m->sig.ret = parse_return_type ();
	  id->methods.push_back (m);
	}
      else
	{
	  FieldDecl f;
	  f.loc = l;
	  f.name = n;
	  f.is_mut = sec_mut;
	  f.is_pub = true;
	  f.type = parse_type ();
	  if (accept (T_ASSIGN))
	    f.def = parse_expr ();
	  id->fields.push_back (f);
	}
    }
  expect (T_RBRACE);
}

void
Parser::parse_const (Attrs attrs, bool is_pub, std::vector<Decl *> &out)
{
  next (); /* const */
  auto one = [&] () {
    ConstDecl *cd = new ConstDecl ();
    cd->attrs = attrs;
    cd->is_pub = is_pub;
    cd->file = fu_;
    cd->loc = loc ();
    cd->name = take_name ();
    /* `const C.NAME type` declares a constant of C, as
       `@[c_extern] __global const NAME type` does.  */
    if (cd->name == "C" && accept (T_DOT))
      {
	GlobalDecl *gd = new GlobalDecl ();
	gd->attrs = attrs;
	Attr ext;
	ext.name = "c_extern";
	ext.loc = cd->loc;
	gd->attrs.push_back (ext);
	gd->is_pub = is_pub;
	gd->is_const = true;
	gd->file = fu_;
	gd->loc = loc ();
	gd->name = take_name ();
	gd->type = parse_type ();
	out.push_back (gd);
	return;
      }
    expect (T_ASSIGN);
    const_value_ = true;
    cd->value = parse_expr ();
    const_value_ = false;
    out.push_back (cd);
  };
  if (at (T_LPAREN))
    {
      next ();
      while (!at (T_RPAREN) && !at (T_EOF))
	{
	  if (accept (T_SEMI) || accept (T_COMMA))
	    continue;
	  one ();
	}
      expect (T_RPAREN);
    }
  else
    one ();
}

void
Parser::parse_global (Attrs attrs, bool is_pub, std::vector<Decl *> &out)
{
  next (); /* __global */
  auto one = [&] () {
    GlobalDecl *gd = new GlobalDecl ();
    gd->attrs = attrs;
    gd->file = fu_;
    gd->is_pub = is_pub;
    if (accept (K_VOLATILE))
      gd->is_volatile = true;
    if (accept (K_CONST))
      gd->is_const = true;
    if (accept (K_VOLATILE))
      gd->is_volatile = true;
    gd->loc = loc ();
    gd->name = take_name ();
    if (accept (T_ASSIGN))
      gd->value = parse_expr ();
    else
      {
	gd->type = parse_type ();
	if (accept (T_ASSIGN))
	  gd->value = parse_expr ();
      }
    out.push_back (gd);
  };
  if (at (T_LPAREN))
    {
      next ();
      while (!at (T_RPAREN) && !at (T_EOF))
	{
	  if (accept (T_SEMI) || accept (T_COMMA))
	    continue;
	  if (at (T_ATTR_OPEN))
	    {
	      parse_attrs (attrs);
	      continue;
	    }
	  one ();
	}
      expect (T_RPAREN);
    }
  else
    one ();
}

/* ---------------------------------------------------------------------
   Types.  */

bool
Parser::type_start () const
{
  switch (kind ())
    {
    case T_NAME: case T_AMP: case T_AND: case T_LBRACKET: case T_QUESTION:
    case T_NOT: case K_FN: case K_SHARED: case K_ATOMIC: case T_LPAREN:
    case K_STRUCT: case K_UNION: case T_ELLIPSIS: case K_NONE:
      return true;
    case T_DOLLAR:
      /* `$comptime(f())`, the type that F returns.  */
      return peek_kind () == T_NAME && peek ().val == "comptime"
	     && peek_kind (2) == T_LPAREN;
    case K_TYPEOF:
      {
	/* `typeof(x)`, but not `typeof(x).payload_type` and the like.  */
	if (peek_kind () != T_LPAREN)
	  return false;
	size_t j = pos_ + 2;
	int depth = 1;
	while (j < toks_.size () && depth > 0 && toks_[j].kind != T_EOF)
	  {
	    if (toks_[j].kind == T_LPAREN)
	      depth++;
	    else if (toks_[j].kind == T_RPAREN)
	      depth--;
	    j++;
	  }
	return depth == 0 && !(j < toks_.size () && toks_[j].kind == T_DOT);
      }
    default:
      return false;
    }
}

TypeRef *
Parser::parse_type_name ()
{
  TypeRef *t = new_typeref (TR_NAME, loc ());
  std::string n = take_name ();
  if (at (T_DOT) && !cur ().nl_before && (peek_kind () == T_NAME
					  || tok_is_keyword (peek_kind ())))
    {
      next ();
      t->mod = n;
      n = take_name ();
      /* Deeper module paths are not used in type names, but tolerate
	 C.struct names with dots.  */
    }
  t->name = n;
  if (t->mod.empty () && n == "chan")
    {
      t->kind = TR_CHAN;
      t->elem = parse_type ();
      return t;
    }
  if (t->mod.empty () && n == "thread")
    {
      t->kind = TR_THREAD;
      /* `thread (int, int)`, the `(` apart from `thread`: of a function
	 that returns several values.  */
      bool spaced = !cur ().nl_before && pos_ > 0
		    && LOCATION_LINE (cur ().loc)
		       == LOCATION_LINE (toks_[pos_ - 1].loc)
		    && LOCATION_COLUMN (cur ().loc)
		       > LOCATION_COLUMN (toks_[pos_ - 1].loc) + 6;
      bool tuple = at (T_LPAREN) && spaced;
      /* `thread [3]u32` and `thread []int`, the `[` apart from `thread`
	 too: of a function that returns an array.  */
      bool array = at (T_LBRACKET) && spaced;
      if (!cur ().nl_before && type_start ()
	  && (!at (T_LPAREN) || tuple) && (!at (T_LBRACKET) || array))
	t->elem = parse_type ();
      else if (!cur ().nl_before && (at (T_QUESTION) || at (T_NOT)))
	t->elem = parse_type ();
      return t;
    }
  if (t->mod.empty () && n == "map" && at (T_LBRACKET))
    {
      t->kind = TR_MAP;
      next ();
      t->elem = parse_type ();
      expect (T_RBRACKET);
      t->elem2 = parse_type ();
      return t;
    }
  if (at (T_LBRACKET) && !cur ().nl_before)
    {
      /* Generic arguments.  */
      next ();
      while (!at (T_RBRACKET) && !at (T_EOF))
	{
	  t->args.push_back (parse_type ());
	  if (!accept (T_COMMA))
	    break;
	}
      expect (T_RBRACKET);
    }
  return t;
}

TypeRef *
Parser::parse_type ()
{
  location_t l = loc ();
  switch (kind ())
    {
    case K_TYPEOF:
      if (peek_kind () == T_LPAREN)
	{
	  /* `typeof(expr)`: the type of the expression, as with the
	     official compiler, or a type related to it, as
	     `typeof(expr).payload_type`.  */
	  next ();
	  next ();
	  TypeRef *t = new_typeref (TR_TYPEOF, l);
	  int saved = no_struct_init_;
	  no_struct_init_ = 0;
	  t->size = parse_expr ();
	  no_struct_init_ = saved;
	  expect (T_RPAREN);
	  auto meta = [] (const std::string &n) {
	    return n == "key_type" || n == "value_type"
		   || n == "element_type" || n == "payload_type"
		   || n == "pointee_type" || n == "unaliased_typ";
	  };
	  if (at (T_DOT) && !cur ().nl_before && peek_kind () == T_NAME
	      && meta (peek ().val))
	    {
	      Expr *base = new_expr (E_TYPEOF, l);
	      base->a = t->size;
	      while (at (T_DOT) && peek_kind () == T_NAME
		     && meta (peek ().val))
		{
		  next ();
		  Expr *sel = new_expr (E_SELECTOR, loc ());
		  sel->a = base;
		  sel->name = take_name ();
		  base = sel;
		}
	      t->size = base;
	    }
	  return t;
	}
      return parse_type_name ();
    case T_AMP:
      {
	next ();
	TypeRef *t = new_typeref (TR_PTR, l);
	t->elem = parse_type ();
	return t;
      }
    case T_AND:
      {
	/* && is two pointer levels.  */
	next ();
	TypeRef *inner = new_typeref (TR_PTR, l);
	inner->elem = parse_type ();
	TypeRef *t = new_typeref (TR_PTR, l);
	t->elem = inner;
	return t;
      }
    case T_QUESTION:
    case T_NOT:
      {
	bool opt = at (T_QUESTION);
	next ();
	TypeRef *t = new_typeref (opt ? TR_OPTION : TR_RESULT, l);
	if (type_start () && !cur ().nl_before && !at (T_LBRACE))
	  t->elem = parse_type ();
	return t;
      }
    case T_LBRACKET:
      {
	next ();
	if (accept (T_RBRACKET))
	  {
	    TypeRef *t = new_typeref (TR_ARRAY, l);
	    t->elem = parse_type ();
	    return t;
	  }
	TypeRef *t = new_typeref (TR_FIXED, l);
	t->size = parse_expr ();
	expect (T_RBRACKET);
	t->elem = parse_type ();
	return t;
      }
    case T_ELLIPSIS:
      {
	next ();
	TypeRef *t = new_typeref (TR_VARIADIC, l);
	t->elem = parse_type ();
	return t;
      }
    case K_FN:
      {
	next ();
	TypeRef *t = new_typeref (TR_FN, l);
	t->sig = new FnSig ();
	if (at (T_LBRACKET))
	  {
	    /* Generic function type parameters are not supported; skip.  */
	    std::vector<std::string> gp;
	    parse_generic_params (gp, nullptr);
	  }
	parse_params (*t->sig, true);
	t->sig->ret = parse_return_type ();
	return t;
      }
    case K_SHARED:
    case K_ATOMIC:
      {
	bool sh = at (K_SHARED);
	next ();
	TypeRef *t = new_typeref (sh ? TR_SHARED : TR_ATOMIC, l);
	t->elem = parse_type ();
	return t;
      }
    case T_LPAREN:
      {
	next ();
	TypeRef *t = new_typeref (TR_TUPLE, l);
	while (!at (T_RPAREN) && !at (T_EOF))
	  {
	    t->args.push_back (parse_type ());
	    if (!accept (T_COMMA))
	      break;
	  }
	expect (T_RPAREN);
	if (t->args.size () == 1)
	  return t->args[0];
	return t;
      }
    case K_STRUCT:
    case K_UNION:
      {
	bool is_union = at (K_UNION);
	next ();
	TypeRef *t = new_typeref (is_union ? TR_ANON_UNION : TR_ANON_STRUCT,
				  l);
	StructDecl *sd = new StructDecl ();
	sd->loc = l;
	sd->is_union = is_union;
	sd->file = fu_;
	parse_struct_body (sd);
	t->anon = sd;
	return t;
      }
    case K_NONE:
      {
	next ();
	TypeRef *t = new_typeref (TR_NAME, l);
	t->name = "none";
	return t;
      }
    case T_NAME:
      return parse_type_name ();
    case T_DOLLAR:
      {
	/* `$comptime(f())`, the type that F returns.  */
	if (type_start ())
	  {
	    next ();
	    next ();
	    next ();
	    TypeRef *t = new_typeref (TR_COMPTIME, l);
	    int saved = no_struct_init_;
	    no_struct_init_ = 0;
	    t->size = parse_expr ();
	    no_struct_init_ = saved;
	    expect (T_RPAREN);
	    return t;
	  }
	/* Compile-time type groups: $int, $array, ...  */
	next ();
	TypeRef *t = new_typeref (TR_NAME, l);
	t->name = "$" + take_name ();
	return t;
      }
    default:
      if (tok_is_keyword (kind ()))
	return parse_type_name ();
      error_at (l, "expected a type, found %qs", tok_kind_name (kind ()));
      errors_++;
      {
	TypeRef *t = new_typeref (TR_NAME, l);
	t->name = "int";
	if (!at (T_EOF) && !at (T_RBRACE))
	  next ();
	return t;
      }
    }
}

/* Convert an expression that was parsed before we knew it denoted a type
   (e.g. a match pattern) into a type reference.  */

TypeRef *
Parser::expr_to_typeref (Expr *e)
{
  if (!e)
    return nullptr;
  switch (e->kind)
    {
    case E_TYPE:
      return e->type;
    case E_IDENT:
      {
	TypeRef *t = new_typeref (TR_NAME, e->loc);
	t->name = e->name;
	t->mod = e->mod;
	t->args = e->targs;
	return t;
      }
    case E_SELECTOR:
      if (e->a && e->a->kind == E_IDENT)
	{
	  TypeRef *t = new_typeref (TR_NAME, e->loc);
	  t->mod = e->a->name;
	  t->name = e->name;
	  t->args = e->targs;
	  return t;
	}
      return nullptr;
    case E_PREFIX:
      if (e->op == T_AMP)
	{
	  TypeRef *inner = expr_to_typeref (e->a);
	  if (!inner)
	    return nullptr;
	  TypeRef *t = new_typeref (TR_PTR, e->loc);
	  t->elem = inner;
	  return t;
	}
      return nullptr;
    case E_NONE:
      {
	TypeRef *t = new_typeref (TR_NAME, e->loc);
	t->name = "none";
	return t;
      }
    default:
      return nullptr;
    }
}

/* ---------------------------------------------------------------------
   Statements.  */

Block *
Parser::parse_block ()
{
  Block *b = new Block ();
  b->loc = loc ();
  if (!expect (T_LBRACE))
    return b;
  int saved = no_struct_init_;
  bool saved_const = const_value_;
  no_struct_init_ = 0;
  const_value_ = false;
  parse_stmts_until_rbrace (b->stmts);
  no_struct_init_ = saved;
  const_value_ = saved_const;
  b->end_loc = loc ();
  expect (T_RBRACE);
  return b;
}

void
Parser::parse_stmts_until_rbrace (std::vector<Stmt *> &out)
{
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI))
	continue;
      size_t before = pos_;
      Stmt *s = parse_stmt ();
      if (s)
	out.push_back (s);
      if (pos_ == before)
	sync_to_line ();
    }
}

/* Whether the tokens at I form a type followed by `)' or `,'.  */

bool
Parser::definitely_type_at (size_t i) const
{
  if (i >= toks_.size ())
    return false;
  const Token &t = toks_[i];
  auto ends_type = [&] (size_t j) {
    return j < toks_.size () && (toks_[j].kind == T_RPAREN
				 || toks_[j].kind == T_COMMA);
  };
  switch (t.kind)
    {
    case T_AMP:
      return definitely_type_at (i + 1);
    case T_QUESTION:
    case T_NOT:
      return definitely_type_at (i + 1) || ends_type (i + 1);
    case K_FN:
      return i + 1 < toks_.size () && toks_[i + 1].kind == T_LPAREN;
    case T_LBRACKET:
      {
	size_t j = i + 1;
	int depth = 1;
	while (j < toks_.size () && depth > 0)
	  {
	    if (toks_[j].kind == T_LBRACKET)
	      depth++;
	    else if (toks_[j].kind == T_RBRACKET)
	      depth--;
	    else if (toks_[j].kind == T_EOF || (depth == 1
						&& toks_[j].kind == T_COMMA))
	      return false;
	    j++;
	  }
	/* `[a]!` is a fixed array literal: no type has the elements of a
	   bare `!`.  */
	if (j < toks_.size () && toks_[j].kind == T_NOT && ends_type (j + 1))
	  return false;
	return definitely_type_at (j);
      }
    case T_NAME:
      {
	if (t.val == "map" && i + 1 < toks_.size ()
	    && toks_[i + 1].kind == T_LBRACKET)
	  return true;
	if (t.val == "chan" || t.val == "thread")
	  return true;
	bool typish = is_builtin_type_name (t.val) || is_upper_name (t.val);
	if (!typish)
	  {
	    /* mod.Type */
	    if (i + 2 < toks_.size () && toks_[i + 1].kind == T_DOT
		&& toks_[i + 2].kind == T_NAME && is_upper_name (toks_[i + 2].val))
	      return ends_type (i + 3);
	    return false;
	  }
	if (ends_type (i + 1))
	  return true;
	if (i + 1 < toks_.size () && toks_[i + 1].kind == T_LBRACKET
	    && is_upper_name (t.val))
	  {
	    size_t j = i + 2;
	    int depth = 1;
	    while (j < toks_.size () && depth > 0)
	      {
		if (toks_[j].kind == T_LBRACKET)
		  depth++;
		else if (toks_[j].kind == T_RBRACKET)
		  depth--;
		j++;
	      }
	    return ends_type (j);
	  }
	return false;
      }
    case K_SHARED:
    case K_ATOMIC:
      return true;
    default:
      return false;
    }
}

/* Whether the tokens at I are an array type such as [2][3]int followed
   by `{' or `('.  */

bool
Parser::type_then_brace (size_t i) const
{
  while (i < toks_.size () && toks_[i].kind == T_LBRACKET)
    {
      size_t j = i + 1;
      int depth = 1;
      while (j < toks_.size () && depth > 0)
	{
	  if (toks_[j].kind == T_LBRACKET)
	    depth++;
	  else if (toks_[j].kind == T_RBRACKET)
	    depth--;
	  else if (toks_[j].kind == T_EOF
		   || (depth == 1 && toks_[j].kind == T_COMMA))
	    return false;
	  j++;
	}
      i = j;
    }
  while (i < toks_.size () && (toks_[i].kind == T_AMP
			       || toks_[i].kind == T_QUESTION))
    i++;
  if (i >= toks_.size () || toks_[i].kind != T_NAME)
    return false;
  /* An element of a map type, `[2]map[string]int{}`: its key and then its
     value type.  */
  if (toks_[i].val == "map" && i + 1 < toks_.size ()
      && toks_[i + 1].kind == T_LBRACKET)
    {
      size_t j = i + 2;
      int depth = 1;
      while (j < toks_.size () && depth > 0)
	{
	  if (toks_[j].kind == T_LBRACKET)
	    depth++;
	  else if (toks_[j].kind == T_RBRACKET)
	    depth--;
	  else if (toks_[j].kind == T_EOF)
	    return false;
	  j++;
	}
      return type_then_brace (j);
    }
  /* A channel of elements of a type, `[2][2]chan int{}`.  */
  if (toks_[i].val == "chan" && i + 1 < toks_.size ()
      && !toks_[i + 1].nl_before
      && (toks_[i + 1].kind == T_NAME || toks_[i + 1].kind == T_AMP
	  || toks_[i + 1].kind == T_LBRACKET
	  || toks_[i + 1].kind == T_QUESTION))
    return type_then_brace (i + 1);
  i++;
  if (i + 1 < toks_.size () && toks_[i].kind == T_DOT
      && toks_[i + 1].kind == T_NAME)
    i += 2;
  return i < toks_.size () && (toks_[i].kind == T_LBRACE
			       || toks_[i].kind == T_LPAREN);
}

/* Whether the current keyword, `lock` or `rlock`, names a function that
   is called, `lock(x)` or `lock[T](x)`: a `(` or `[` right after it, as
   the official compiler has it.  */

bool
Parser::keyword_call_p () const
{
  if (pos_ + 1 >= toks_.size ())
    return false;
  const Token &k = toks_[pos_], &n = toks_[pos_ + 1];
  size_t len = k.kind == K_RLOCK ? 5 : 4;
  return (n.kind == T_LPAREN || n.kind == T_LBRACKET)
	 && LOCATION_LINE (n.loc) == LOCATION_LINE (k.loc)
	 && (size_t) LOCATION_COLUMN (n.loc)
	    == (size_t) LOCATION_COLUMN (k.loc) + len;
}

/* Whether the `shared` at the current token is the name of something,
   as the official compiler takes it where what follows it cannot be what
   is shared: `shared := 3`, `[shared, x]`, `shared * 2`.  */

bool
Parser::shared_name_p () const
{
  if (toks_[pos_].kind != K_SHARED || pos_ + 1 >= toks_.size ())
    return false;
  const Token &n = toks_[pos_ + 1];
  if (n.nl_before)
    return true;
  switch (n.kind)
    {
    case T_EOF: case T_DECL_ASSIGN: case T_ASSIGN: case T_COMMA:
    case T_RPAREN: case T_RBRACKET: case T_RBRACE: case T_DOT: case T_SEMI:
    case T_PLUS: case T_MINUS: case T_STAR: case T_SLASH: case T_PERCENT:
    case T_POW: case T_PIPE: case T_CARET: case T_SHL: case T_SHR:
    case T_USHR: case T_AND: case T_OR: case T_EQ: case T_NE: case T_LT:
    case T_LE: case T_GT: case T_GE: case T_PLUS_ASSIGN:
    case T_MINUS_ASSIGN: case T_STAR_ASSIGN: case T_SLASH_ASSIGN:
    case T_PERCENT_ASSIGN: case T_POW_ASSIGN: case T_AMP_ASSIGN:
    case T_PIPE_ASSIGN: case T_CARET_ASSIGN: case T_SHL_ASSIGN:
    case T_SHR_ASSIGN: case T_USHR_ASSIGN: case T_AND_ASSIGN:
    case T_OR_ASSIGN: case T_INC: case T_DEC: case K_IN: case T_NOT_IN:
    case K_IS: case T_NOT_IS: case K_AS: case K_OR: case T_STR_MID:
    case T_STR_END:
      return true;
    case T_LPAREN: case T_LBRACKET:
      /* `shared[i]' and `shared(x)', written together.  */
      return LOCATION_LINE (n.loc) == LOCATION_LINE (toks_[pos_].loc)
	     && (size_t) LOCATION_COLUMN (n.loc)
		== (size_t) LOCATION_COLUMN (toks_[pos_].loc) + 6;
    default:
      return false;
    }
}

/* Whether the parameter that starts here at `shared' has that name, as in
   `fn f(shared &T)', as a type follows it, rather than being a shared one,
   `fn f(shared x T)'.  */

bool
Parser::shared_param_name_p () const
{
  if (toks_[pos_].kind != K_SHARED || pos_ + 2 >= toks_.size ())
    return false;
  const Token &n = toks_[pos_ + 1], &m = toks_[pos_ + 2];
  switch (n.kind)
    {
    case T_AMP: case T_AND: case T_LBRACKET: case T_QUESTION: case T_NOT:
    case K_FN: case K_STRUCT:
      return true;
    case T_NAME:
      if (is_upper_name (n.val))
	return true;
      if (n.val == "map")
	return m.kind == T_LBRACKET;
      return is_builtin_type_name (n.val)
	     && (m.kind == T_COMMA || m.kind == T_RPAREN || m.nl_before);
    default:
      return false;
    }
}

bool
Parser::looks_like_for_in () const
{
  /* [mut] name [, [mut] name] in  */
  size_t i = pos_;
  if (toks_[i].kind == K_MUT)
    i++;
  /* `type`, as with the official compiler, may name a variable.  */
  if (toks_[i].kind != T_NAME && toks_[i].kind != K_TYPE)
    return false;
  i++;
  if (toks_[i].kind == K_IN)
    return true;
  if (toks_[i].kind != T_COMMA)
    return false;
  i++;
  if (toks_[i].kind == K_MUT)
    i++;
  if (toks_[i].kind != T_NAME && toks_[i].kind != K_TYPE)
    return false;
  i++;
  return toks_[i].kind == K_IN;
}

Stmt *
Parser::parse_for ()
{
  location_t l = loc ();
  next (); /* for */
  if (at (T_LBRACE))
    {
      Stmt *s = new_stmt (S_FOR, l);
      s->body = parse_block ();
      return s;
    }
  if (looks_like_for_in ())
    {
      Stmt *s = new_stmt (S_FOR_IN, l);
      bool m1 = accept (K_MUT);
      location_t l1 = loc ();
      std::string n1 = take_name ();
      if (accept (T_COMMA))
	{
	  s->key_var = n1;
	  s->key_mut = m1;
	  s->key_loc = l1;
	  s->val_mut = accept (K_MUT);
	  s->val_loc = loc ();
	  s->val_var = take_name ();
	}
      else
	{
	  s->val_var = n1;
	  s->val_mut = m1;
	  s->val_loc = l1;
	}
      expect (K_IN);
      no_struct_init_++;
      Expr *e = parse_expr ();
      if (at (T_DOTDOT))
	{
	  location_t rl = loc ();
	  next ();
	  Expr *r = new_expr (E_RANGE, rl);
	  r->a = e;
	  r->b = parse_expr ();
	  e = r;
	}
      no_struct_init_--;
      s->expr = e;
      s->body = parse_block ();
      return s;
    }
  /* C-style or condition loop: look for a `;' before the body.  */
  bool is_c = false;
  {
    int depth = 0;
    /* The body of a function literal in the header is not the loop's, nor
       are the blocks of `unsafe', `if' and `match' there.  */
    bool fn_lit = false;
    int blocks = 0;
    for (size_t i = pos_; i < toks_.size (); i++)
      {
	TokKind k = toks_[i].kind;
	if (k == T_LPAREN || k == T_LBRACKET)
	  depth++;
	else if (k == T_RPAREN || k == T_RBRACKET)
	  depth--;
	else if (k == K_FN && depth == 0)
	  fn_lit = true;
	else if ((k == K_IF || k == K_MATCH || k == K_UNSAFE || k == K_ELSE)
		 && depth == 0)
	  blocks = 1;
	else if (k == T_LBRACE && depth == 0 && (fn_lit || blocks))
	  {
	    int bd = 0;
	    blocks = 0;
	    for (; i < toks_.size (); i++)
	      {
		if (toks_[i].kind == T_LBRACE)
		  bd++;
		else if (toks_[i].kind == T_RBRACE && --bd == 0)
		  break;
	      }
	    fn_lit = false;
	    continue;
	  }
	else if (k == T_LBRACE && depth == 0)
	  {
	    /* `Name{}` / `Name{ f: x }` struct literal inside the header.  */
	    if (i > 0 && toks_[i - 1].kind == T_NAME
		&& is_upper_name (toks_[i - 1].val)
		&& (toks_[i + 1].kind == T_RBRACE
		    || ((toks_[i + 1].kind == T_NAME)
			&& toks_[i + 2].kind == T_COLON)))
	      {
		int bd = 0;
		for (; i < toks_.size (); i++)
		  {
		    if (toks_[i].kind == T_LBRACE)
		      bd++;
		    else if (toks_[i].kind == T_RBRACE && --bd == 0)
		      break;
		  }
		continue;
	      }
	    break;
	  }
	else if (k == T_SEMI && depth == 0)
	  {
	    is_c = true;
	    break;
	  }
	else if (k == T_EOF)
	  break;
      }
  }
  if (is_c)
    {
      Stmt *s = new_stmt (S_FOR_C, l);
      no_struct_init_++;
      if (!at (T_SEMI))
	s->init = parse_simple_stmt ();
      expect (T_SEMI);
      if (!at (T_SEMI))
	s->expr = parse_expr ();
      expect (T_SEMI);
      if (!at (T_LBRACE))
	s->post = parse_simple_stmt ();
      no_struct_init_--;
      s->body = parse_block ();
      return s;
    }
  Stmt *s = new_stmt (S_FOR_COND, l);
  no_struct_init_++;
  s->expr = parse_expr ();
  no_struct_init_--;
  s->body = parse_block ();
  return s;
}

/* Parse an expression statement, declaration or assignment.  */

Stmt *
Parser::parse_simple_stmt ()
{
  if (shared_name_p ())
    toks_[pos_].kind = T_NAME;
  location_t l = loc ();
  std::vector<Expr *> lhs;
  std::vector<bool> muts;
  bool is_static = false;
  bool is_volatile = false;
  while (true)
    {
      bool m = false;
      if (at (K_VOLATILE) && lhs.empty ())
	{
	  next ();
	  is_volatile = true;
	}
      if (at (K_MUT))
	{
	  next ();
	  m = true;
	  if (accept (K_STATIC))
	    is_static = true;
	  if (accept (K_VOLATILE))
	    is_volatile = true;
	}
      else if (at (K_SHARED))
	{
	  /* `shared x := ...` */
	  next ();
	  m = true;
	  Expr *e = parse_expr ();
	  e->is_shared = true;
	  lhs.push_back (e);
	  muts.push_back (m);
	  if (accept (T_COMMA))
	    continue;
	  break;
	}
      else if (at (K_ATOMIC) && peek_kind () == T_NAME)
	{
	  /* `atomic x := ...`: a mutable variable of atomic accesses.  */
	  next ();
	  m = true;
	  Expr *e = parse_expr ();
	  e->is_atomic = true;
	  lhs.push_back (e);
	  muts.push_back (m);
	  if (accept (T_COMMA))
	    continue;
	  break;
	}
      stmt_shl_ = lhs.empty () && !m;
      Expr *e = parse_expr ();
      stmt_shl_ = false;
      lhs.push_back (e);
      muts.push_back (m);
      if (at (T_COMMA))
	{
	  next ();
	  continue;
	}
      break;
    }
  switch (kind ())
    {
    case T_DECL_ASSIGN:
      {
	Stmt *s = new_stmt (S_DECL, l);
	s->op = kind ();
	next ();
	s->lhs = lhs;
	s->lhs_mut = muts;
	s->is_static = is_static;
	s->is_volatile = is_volatile;
	while (true)
	  {
	    s->rhs.push_back (parse_expr ());
	    if (!accept (T_COMMA))
	      break;
	  }
	return s;
      }
    case T_ASSIGN: case T_PLUS_ASSIGN: case T_MINUS_ASSIGN:
    case T_STAR_ASSIGN: case T_SLASH_ASSIGN: case T_PERCENT_ASSIGN:
    case T_POW_ASSIGN: case T_AMP_ASSIGN: case T_PIPE_ASSIGN:
    case T_CARET_ASSIGN: case T_SHL_ASSIGN: case T_SHR_ASSIGN:
    case T_USHR_ASSIGN: case T_AND_ASSIGN: case T_OR_ASSIGN:
      {
	Stmt *s = new_stmt (S_ASSIGN, l);
	s->op = kind ();
	next ();
	s->lhs = lhs;
	while (true)
	  {
	    s->rhs.push_back (parse_expr ());
	    if (!accept (T_COMMA))
	      break;
	  }
	return s;
      }
    default:
      break;
    }
  if (lhs.size () > 1)
    {
      /* A value list, e.g. the last expression of a block producing
	 multiple values.  */
      Stmt *s = new_stmt (S_EXPR, l);
      Expr *t = new_expr (E_TUPLE, l);
      t->args = lhs;
      s->expr = t;
      return s;
    }
  Stmt *s = new_stmt (S_EXPR, l);
  s->expr = lhs[0];
  if (at (T_INC) || at (T_DEC))
    {
      Expr *p = new_expr (E_POSTFIX, loc ());
      p->op = kind ();
      p->a = s->expr;
      next ();
      s->expr = p;
      if (at (T_COMMA))
	{
	  /* `a++, b--` in a C for loop.  */
	  Stmt *blk = new_stmt (S_BLOCK, l);
	  blk->body = new Block ();
	  blk->body->stmts.push_back (s);
	  blk->label = "#noscope";
	  while (accept (T_COMMA))
	    {
	      Stmt *n = parse_simple_stmt ();
	      blk->body->stmts.push_back (n);
	    }
	  return blk;
	}
    }
  return s;
}

Stmt *
Parser::parse_lock_stmt ()
{
  location_t l = loc ();
  Expr *e = new_expr (E_LOCK, l);
  /* As with the official compiler: threads that lock the same values in
     different orders wait for each other for ever.  */
  if (in_lock_)
    error (l, "nested %<lock%> and %<rlock%> blocks are not allowed, lock all "
	   "values in one");
  /* lock a, b; rlock c { } - also `lock a { }`.  */
  while (at (K_LOCK) || at (K_RLOCK))
    {
      bool r = at (K_RLOCK);
      next ();
      while (!at (T_LBRACE) && !at (T_SEMI) && !at (T_EOF))
	{
	  no_struct_init_++;
	  Expr *x = parse_expr ();
	  no_struct_init_--;
	  if (r)
	    e->rargs.push_back (x);
	  else
	    e->args.push_back (x);
	  if (!accept (T_COMMA))
	    break;
	}
      accept (T_SEMI);
    }
  in_lock_++;
  e->block = parse_block ();
  in_lock_--;
  Stmt *s = new_stmt (S_EXPR, l);
  s->expr = e;
  return s;
}

Stmt *
Parser::parse_asm ()
{
  location_t l = loc ();
  next (); /* asm */
  Stmt *s = new_stmt (S_ASM, l);
  /* The header: [volatile] [goto] arch [raw] [intel].  The words are kept
     in asm_lines, the architecture in asm_arch.  */
  while (at (T_NAME) || at (K_VOLATILE) || at (K_GOTO))
    {
      std::string w = cur ().val;
      if (at (T_NAME) && s->asm_arch.empty () && w != "raw" && w != "intel")
	s->asm_arch = w;
      else
	s->asm_lines.push_back (w);
      next ();
    }
  if (s->asm_arch.empty ())
    error (l, "expected the architecture of the %<asm%> block");
  /* The lowering reads the body as text, like V's C backend does.  */
  size_t body_start = cur ().end;
  if (!expect (T_LBRACE))
    return s;
  int depth = 1;
  while (!at (T_EOF))
    {
      if (at (T_LBRACE))
	depth++;
      else if (at (T_RBRACE))
	{
	  depth--;
	  if (depth == 0)
	    break;
	}
      next ();
    }
  size_t body_end = cur ().end ? cur ().end - 1 : 0;
  if (const std::string *text = source_text (fu_->path))
    if (body_end >= body_start && body_end <= text->size ())
      s->text = text->substr (body_start, body_end - body_start);
  expect (T_RBRACE);
  return s;
}

Stmt *
Parser::parse_comptime_stmt ()
{
  location_t l = loc ();
  /* Current token is $.  */
  if (peek_kind () == K_IF)
    {
      next ();
      next ();
      Stmt *s = new_stmt (S_COMPTIME_IF, l);
      no_struct_init_++;
      s->expr = parse_expr ();
      if (accept (T_QUESTION))
	{
	  Expr *q = new_expr (E_OR, s->expr->loc);
	  q->a = s->expr;
	  q->or_kind = OR_PROPAGATE_OPT;
	  s->expr = q;
	}
      no_struct_init_--;
      s->body = parse_block ();
      if (at (T_DOLLAR) && peek_kind () == K_ELSE)
	{
	  next ();
	  next ();
	  if (at (T_DOLLAR) && peek_kind () == K_IF)
	    s->else_stmt = parse_comptime_stmt ();
	  else
	    {
	      Stmt *e = new_stmt (S_BLOCK, loc ());
	      e->body = parse_block ();
	      s->else_stmt = e;
	    }
	}
      return s;
    }
  if (peek_kind () == K_MATCH)
    {
      /* A compile-time match as a chain of compile-time ifs.  */
      next ();
      Expr *m = parse_comptime_match ();
      Stmt *first = nullptr;
      Stmt **link = &first;
      for (auto &br : m->matches)
	{
	  if (br.is_else)
	    {
	      Stmt *b = new_stmt (S_BLOCK, br.loc);
	      b->body = br.body;
	      *link = b;
	      break;
	    }
	  Stmt *s = new_stmt (S_COMPTIME_IF, br.loc);
	  s->expr = comptime_match_cond (m->a, br);
	  s->body = br.body;
	  *link = s;
	  link = &s->else_stmt;
	}
      if (!first)
	{
	  first = new_stmt (S_BLOCK, l);
	  first->body = new Block ();
	  first->body->loc = l;
	}
      return first;
    }
  if (peek_kind () == K_FOR)
    {
      next ();
      next ();
      Stmt *s = new_stmt (S_COMPTIME_FOR, l);
      s->val_var = take_name ();
      expect (K_IN);
      no_struct_init_++;
      s->expr = parse_expr ();
      no_struct_init_--;
      s->body = parse_block ();
      return s;
    }
  Stmt *s = new_stmt (S_EXPR, l);
  s->expr = parse_expr ();
  return s;
}

Stmt *
Parser::parse_stmt ()
{
  location_t l = loc ();
  switch (kind ())
    {
    case K_STRUCT:
    case K_UNION:
      /* A struct of the function, as the official compiler has them.  */
      if (peek_kind () == T_NAME && is_upper_name (peek ().val))
	{
	  Stmt *s = new_stmt (S_STRUCT, l);
	  s->sdecl = parse_struct (Attrs (), false, at (K_UNION));
	  return s;
	}
      break;
    case T_LBRACE:
      {
	/* A map literal, which a literal key followed by `:` starts, is an
	   expression, as the value of a block: `or { {'a': 1} }`.  */
	TokKind k1 = peek_kind ();
	if (((k1 == T_STRING || k1 == T_INT || k1 == T_FLOAT || k1 == T_CHAR)
	     && peek_kind (2) == T_COLON)
	    || (k1 == T_DOT && peek_kind (2) == T_NAME
		&& peek_kind (3) == T_COLON))
	  break;
	Stmt *s = new_stmt (S_BLOCK, l);
	s->body = parse_block ();
	return s;
      }
    case K_FOR:
      return parse_for ();
    case K_RETURN:
      {
	Stmt *s = new_stmt (S_RETURN, l);
	next ();
	if (!at (T_RBRACE) && !cur ().nl_before && !at (T_SEMI)
	    && !at (T_EOF))
	  {
	    while (true)
	      {
		s->rhs.push_back (parse_expr ());
		if (!accept (T_COMMA))
		  break;
	      }
	  }
	return s;
      }
    case K_BREAK:
    case K_CONTINUE:
      {
	Stmt *s = new_stmt (at (K_BREAK) ? S_BREAK : S_CONTINUE, l);
	next ();
	if (at (T_NAME) && !cur ().nl_before)
	  {
	    s->label = cur ().val;
	    next ();
	  }
	return s;
      }
    case K_GOTO:
      {
	Stmt *s = new_stmt (S_GOTO, l);
	next ();
	s->label = take_name ();
	return s;
      }
    case K_DEFER:
      {
	Stmt *s = new_stmt (S_DEFER, l);
	next ();
	if (at (T_LPAREN) && peek_kind () == K_FN && peek_kind (2) == T_RPAREN)
	  {
	    next ();
	    next ();
	    next ();
	    s->fn_scope = true;
	  }
	s->body = parse_block ();
	return s;
      }
    case K_ASSERT:
      {
	Stmt *s = new_stmt (S_ASSERT, l);
	next ();
	s->expr = parse_expr ();
	if (accept (T_COMMA))
	  s->msg = parse_expr ();
	return s;
      }
    case K_UNSAFE:
      if (peek_kind () == T_LBRACE)
	{
	  /* An unsafe block used as a statement; it may still be followed
	     by an operator if used as an expression (rare).  */
	  size_t save = pos_;
	  next ();
	  in_unsafe_++;
	  Block *b = parse_block ();
	  in_unsafe_--;
	  if (at (T_DOT) || at (T_LBRACKET) || (!cur ().nl_before
						&& infix_prec (kind ()) > 0))
	    {
	      pos_ = save;
	      return parse_simple_stmt ();
	    }
	  Stmt *s = new_stmt (S_BLOCK, l);
	  s->body = b;
	  s->is_unsafe = true;
	  return s;
	}
      break;
    case K_LOCK:
    case K_RLOCK:
      if (keyword_call_p ())
	{
	  toks_[pos_].kind = T_NAME;
	  break;
	}
      return parse_lock_stmt ();
    case K_ASM:
      return parse_asm ();
    case T_DOLLAR:
      if (peek_kind () == K_IF || peek_kind () == K_FOR)
	return parse_comptime_stmt ();
      break;
    case T_HASH_LINE:
      {
	error_at (l, "%<#%s%> directives are not supported by gvc",
		  cur ().val.c_str ());
	errors_++;
	next ();
	return nullptr;
      }
    case T_NAME:
      if (peek_kind () == T_COLON && !peek ().nl_before)
	{
	  /* A label.  */
	  Stmt *s = new_stmt (S_LABEL, l);
	  s->label = cur ().val;
	  next ();
	  next ();
	  if (at (K_FOR) && !cur ().nl_before)
	    {
	      Stmt *f = parse_for ();
	      f->label = s->label;
	      Stmt *blk = new_stmt (S_BLOCK, l);
	      blk->body = new Block ();
	      blk->body->stmts.push_back (s);
	      blk->body->stmts.push_back (f);
	      blk->is_unsafe = false;
	      blk->label = "#label-for";
	      return blk;
	    }
	  return s;
	}
      break;
    case K_FN:
      if (peek_kind () == T_NAME)
	{
	  error (l, "nested named functions are not allowed in V; use an "
		    "anonymous function");
	  FnDecl *fd = parse_fn (Attrs (), false);
	  (void) fd;
	  return nullptr;
	}
      break;
    case T_ATTR_OPEN:
      {
	/* Attributes on statements (e.g. @[inline] on a closure) are
	   ignored.  */
	Attrs a;
	parse_attrs (a);
	return nullptr;
      }
    default:
      break;
    }
  return parse_simple_stmt ();
}

/* ---------------------------------------------------------------------
   Expressions.  */

int
Parser::infix_prec (TokKind k) const
{
  switch (k)
    {
    case T_ARROW:
      return 1;
    case T_OR:
      return 2;
    case T_AND:
      return 3;
    case T_EQ: case T_NE: case T_LT: case T_LE: case T_GT: case T_GE:
    case K_IN: case T_NOT_IN: case K_IS: case T_NOT_IS:
      return 4;
    case T_DOTDOT:
      return range_ok_ ? 5 : 0;
    case T_PLUS: case T_MINUS: case T_PIPE: case T_CARET:
      return 6;
    case T_STAR: case T_SLASH: case T_PERCENT: case T_SHL: case T_SHR:
    case T_USHR: case T_AMP:
      return 7;
    case T_POW:
      return 8;
    default:
      return 0;
    }
}

Expr *
Parser::parse_expr (int min_prec)
{
  bool stmt_shl = stmt_shl_;
  stmt_shl_ = false;
  Expr *lhs = parse_unary ();
  while (true)
    {
      TokKind k = kind ();
      /* At the start of a statement, `<<` appends to an array and its
	 right side is the whole remaining expression.  */
      if (stmt_shl && k == T_SHL && !cur ().nl_before
	  && lhs->kind != E_CALL)
	{
	  location_t l = loc ();
	  next ();
	  Expr *e = new_expr (E_INFIX, l);
	  e->op = T_SHL;
	  e->a = lhs;
	  e->b = parse_expr (0);
	  lhs = e;
	  stmt_shl = false;
	  continue;
	}
      stmt_shl = false;
      int p = infix_prec (k);
      if (p == 0 || p <= min_prec)
	break;
      /* Operators that can start a new statement must be on the same
	 line as the left operand.  */
      if (cur ().nl_before && k != T_AND && k != T_OR)
	break;
      location_t l = loc ();
      next ();
      if (k == K_IS || k == T_NOT_IS)
	{
	  Expr *e = new_expr (E_IS, l);
	  e->a = lhs;
	  e->flag = k == T_NOT_IS;
	  /* Named sum variant: `x is Expr.Count`.  */
	  e->type = parse_type ();
	  if (at (T_DOT) && e->type->kind == TR_NAME && !cur ().nl_before)
	    {
	      next ();
	      e->name = take_name ();
	    }
	  lhs = e;
	  continue;
	}
      bool saved_range = range_ok_;
      range_ok_ = (k == K_IN || k == T_NOT_IN);
      Expr *rhs = parse_expr (k == T_POW ? p - 1 : p);
      range_ok_ = saved_range;
      if (k == T_DOTDOT)
	{
	  Expr *r = new_expr (E_RANGE, l);
	  r->a = lhs;
	  r->b = rhs;
	  lhs = r;
	  continue;
	}
      Expr *e = new_expr (E_INFIX, l);
      e->op = k;
      e->a = lhs;
      e->b = rhs;
      lhs = e;
    }
  return lhs;
}

Expr *
Parser::parse_unary ()
{
  location_t l = loc ();
  switch (kind ())
    {
    case T_MINUS: case T_PLUS: case T_NOT: case T_TILDE: case T_STAR:
    case T_ARROW:
      {
	TokKind k = kind ();
	/* `-123.66.str()`: a negative number literal, which the selector
	   applies to, as with the official compiler.  */
	if (k == T_MINUS && (peek_kind () == T_INT || peek_kind () == T_FLOAT)
	    && peek_kind (2) == T_DOT && !peek (2).nl_before
	    && (peek_kind (3) == T_NAME || tok_is_keyword (peek_kind (3))))
	  {
	    next ();
	    Expr *neg = new_expr (E_PREFIX, l);
	    neg->op = T_MINUS;
	    neg->a = parse_primary ();
	    return parse_postfix (neg);
	  }
	next ();
	Expr *e = new_expr (E_PREFIX, l);
	e->op = k;
	if (k == T_ARROW)
	  recv_operand_ = true;
	e->a = parse_unary ();
	recv_operand_ = false;
	if (k == T_ARROW)
	  {
	    /* `<-ch or { }`, `<-ch ?` */
	    e = parse_postfix (e);
	  }
	/* As with the official compiler, ** binds tighter than a sign or
	   ~: -2 ** 2 is -(2 ** 2).  */
	if ((k == T_MINUS || k == T_PLUS || k == T_TILDE) && at (T_POW)
	    && !cur ().nl_before)
	  {
	    location_t pl = loc ();
	    next ();
	    Expr *pw = new_expr (E_INFIX, pl);
	    pw->op = T_POW;
	    pw->a = e->a;
	    pw->b = parse_expr (infix_prec (T_POW) - 1);
	    e->a = pw;
	  }
	return e;
      }
    case T_AMP:
      {
	next ();
	Expr *e = new_expr (E_PREFIX, l);
	e->op = T_AMP;
	e->a = parse_unary ();
	/* &Type(x).field, &Type(x)[i] and &Type(x).method(): the & makes
	   the conversion a pointer cast, whose result the selector, index
	   or call then applies to, as in `&char(p).vstring()`.  */
	Expr *r = e->a;
	Expr **base = nullptr;
	if (r->kind == E_SELECTOR || r->kind == E_INDEX)
	  base = &r->a;
	else if (r->kind == E_CALL && r->a && r->a->kind == E_SELECTOR)
	  base = &r->a->a;
	if (base && *base && looks_like_cast (*base))
	  {
	    e->a = *base;
	    *base = e;
	    return r;
	  }
	/* &Foo{...}.method(): as with the official compiler, the method
	   of the struct made on the heap, which the rest of the chain then
	   applies to; a member of it alone is refused.  */
	Expr **root = &e->a;
	Expr *parent = nullptr, *grand = nullptr;
	while (*root
	       && ((*root)->kind == E_SELECTOR || (*root)->kind == E_INDEX
		   || ((*root)->kind == E_CALL && (*root)->a
		       && (*root)->a->kind == E_SELECTOR))
	       && (*root)->a)
	  {
	    grand = parent;
	    parent = *root;
	    root = &(*root)->a;
	  }
	if (parent && *root && (*root)->kind == E_STRUCT_INIT)
	  {
	    if (parent->kind == E_SELECTOR && grand && grand->kind == E_CALL
		&& grand->a == parent)
	      {
		e->a = *root;
		*root = e;
		return r;
	      }
	    error_at (l, "should not create object instance on the heap to "
			 "simply access a member");
	  }
	return e;
      }
    case T_POW:
      {
	/* **p - two dereferences.  */
	next ();
	Expr *inner = new_expr (E_PREFIX, l);
	inner->op = T_STAR;
	inner->a = parse_unary ();
	Expr *e = new_expr (E_PREFIX, l);
	e->op = T_STAR;
	e->a = inner;
	return e;
      }
    case T_AND:
      {
	/* &&x */
	next ();
	Expr *inner = new_expr (E_PREFIX, l);
	inner->op = T_AMP;
	inner->a = parse_unary ();
	Expr *e = new_expr (E_PREFIX, l);
	e->op = T_AMP;
	e->a = inner;
	return e;
      }
    case K_MUT:
      {
	/* `mut x` inside conditions: `if mut x is T`, `match mut x`.  */
	next ();
	Expr *e = parse_unary ();
	e->is_mut = true;
	return e;
      }
    default:
      {
	bool stop_or = recv_operand_;
	recv_operand_ = false;
	Expr *p = parse_primary ();
	return parse_postfix (p, stop_or);
      }
    }
}

bool
Parser::looks_like_generic_args () const
{
  /* Current token is `['.  Decide whether this starts generic arguments
     (followed by `(` or `{` or `.`) rather than an index.  */
  size_t i = pos_ + 1;
  int depth = 1, parens = 0;
  bool all_types = true;
  bool first = true;
  bool literal = false;
  while (i < toks_.size () && depth > 0)
    {
      const Token &t = toks_[i];
      /* As with the official compiler, a literal of a type stands for the
	 type as a type argument, `decode[[]string{}](s)'.  */
      if (t.kind == T_LBRACE && depth == 1 && parens == 0 && !first)
	{
	  for (int braces = 0; i < toks_.size () && toks_[i].kind != T_EOF;
	       i++)
	    if (toks_[i].kind == T_LBRACE)
	      braces++;
	    else if (toks_[i].kind == T_RBRACE && --braces == 0)
	      break;
	  literal = true;
	  i++;
	  continue;
	}
      /* A value that is cast, `seen[int(b)]', but not the results of a
	 `thread (int, int)'.  */
      if (depth == 1 && parens == 0 && t.kind == T_NAME && t.val != "thread"
	  && i + 1 < toks_.size () && toks_[i + 1].kind == T_LPAREN)
	all_types = false;
      if (depth == 1 && first)
	{
	  if (t.kind == T_NAME)
	    {
	      /* `void` too, as a type argument: `f[void]`.  */
	      if (!is_upper_name (t.val) && !is_builtin_type_name (t.val)
		  && t.val != "void" && !(toks_[i + 1].kind == T_DOT))
		all_types = false;
	      /* mod.name is a value, as types are capitalized: mod.Type;
		 also x.type and the like, of a keyword.  */
	      if (toks_[i + 1].kind == T_DOT && i + 2 < toks_.size ()
		  && ((toks_[i + 2].kind == T_NAME
		       && !is_upper_name (toks_[i + 2].val)
		       && !is_builtin_type_name (toks_[i + 2].val))
		      || tok_is_keyword (toks_[i + 2].kind)))
		all_types = false;
	    }
	  else if (t.kind == T_NOT)
	    {
	      /* A Result type, !T, rather than a negation.  */
	      const Token &n = toks_[i + 1];
	      if (!(n.kind == T_NAME
		    && (is_upper_name (n.val) || is_builtin_type_name (n.val))))
		all_types = false;
	    }
	  else if (!(t.kind == T_AMP || t.kind == T_LBRACKET
		     || t.kind == T_QUESTION || t.kind == K_FN
		     || t.kind == T_AND || t.kind == K_SHARED
		     || t.kind == K_ATOMIC))
	    all_types = false;
	  first = false;
	}
      if (t.kind == T_LBRACKET)
	depth++;
      else if (t.kind == T_RBRACKET)
	{
	  depth--;
	  if (depth == 0)
	    break;
	}
      else if (t.kind == T_EOF)
	return false;
      else if (t.kind == T_LPAREN)
	parens++;
      else if (t.kind == T_RPAREN)
	parens--;
      else if (depth == 1 && parens == 0 && t.kind == T_COMMA)
	first = true;
      if (depth == 1
	  && (t.kind == T_INT || t.kind == T_STRING || t.kind == T_DOTDOT
	      || t.kind == T_PLUS || t.kind == T_MINUS || t.kind == T_CHAR
	      || t.kind == T_STAR))
	all_types = false;
      i++;
    }
  if (!all_types || i + 1 >= toks_.size ())
    return false;
  TokKind after = toks_[i + 1].kind;
  return (after == T_LPAREN || ((after == T_LBRACE || after == T_DOT)
				&& !literal))
	 && !toks_[i + 1].nl_before;
}

/* Current token is `[' after a name.  Decide whether the brackets hold
   type arguments alone, as those of a generic function used as a value
   (identity[int]), whatever follows them: every token must be one of a
   type's, names of types (capitalized, builtin, or mod.Type), &, ?, !,
   [], the lengths of fixed arrays, and function types.  C.NAME reads as a
   value, as does anything in a translated file, whose constants may be
   capitalized.  */

bool
Parser::looks_like_type_args_value () const
{
  if (fu_ && fu_->is_translated)
    return false;
  size_t i = pos_ + 1;
  int depth = 1;
  int parens = 0;
  bool any = false;
  while (i + 2 < toks_.size ())
    {
      const Token &t = toks_[i];
      switch (t.kind)
	{
	case T_LBRACKET:
	  depth++;
	  /* The length of a fixed array: [4]u8.  */
	  if (toks_[i + 1].kind == T_INT && toks_[i + 2].kind == T_RBRACKET)
	    i++;
	  break;
	case T_RBRACKET:
	  if (--depth == 0)
	    return any && parens == 0;
	  break;
	case T_LPAREN:
	  /* Only the parameters of a function type.  */
	  if (toks_[i - 1].kind != K_FN)
	    return false;
	  parens++;
	  break;
	case T_RPAREN:
	  if (--parens < 0)
	    return false;
	  break;
	case T_COMMA:
	case T_AMP:
	case T_AND:
	case T_QUESTION:
	case K_FN:
	case K_SHARED:
	case K_MUT:
	  break;
	case T_NOT:
	  if (toks_[i + 1].kind != T_NAME)
	    return false;
	  break;
	case T_NAME:
	  if (toks_[i + 1].kind == T_DOT)
	    {
	      if (t.val == "C" || toks_[i + 2].kind != T_NAME
		  || !is_upper_name (toks_[i + 2].val))
		return false;
	      i += 2;
	    }
	  else if (!is_upper_name (t.val) && !is_builtin_type_name (t.val)
		   && t.val != "chan" && t.val != "void")
	    return false;
	  any = true;
	  break;
	default:
	  return false;
	}
      i++;
    }
  return false;
}

bool
Parser::looks_like_struct_init () const
{
  /* Current token is `{'.  In conditions, only accept clear struct
     initializers: `{}` or `{ name: ...`.  In match patterns, never.  */
  if (no_struct_init_ == 0)
    return true;
  if (no_struct_init_ >= 1000)
    return false;
  if (peek_kind () == T_RBRACE)
    return true;
  if ((peek_kind () == T_NAME || tok_is_keyword (peek_kind ()))
      && peek_kind (2) == T_COLON && !peek (2).nl_before)
    return true;
  return false;
}

Expr *
Parser::parse_string ()
{
  location_t l = loc ();
  if (at (T_STRING))
    {
      Expr *e = new_expr (E_STRING, l);
      e->name = cur ().val;
      e->str_kind = cur ().str_kind;
      e->quote = cur ().quote;
      next ();
      return e;
    }
  /* Interpolated string.  */
  Expr *e = new_expr (E_INTERP, l);
  e->str_kind = cur ().str_kind;
  e->quote = cur ().quote;
  e->names.push_back (cur ().val);
  next ();
  while (true)
    {
      Expr *x = parse_expr ();
      e->args.push_back (x);
      if (at (T_STR_MID))
	{
	  e->fmts.push_back (cur ().fmt);
	  e->names.push_back (cur ().val);
	  next ();
	  continue;
	}
      if (at (T_STR_END))
	{
	  e->fmts.push_back (cur ().fmt);
	  e->names.push_back (cur ().val);
	  next ();
	  break;
	}
      error (loc (), "expected '}' in string interpolation");
      /* Skip to the end of the string.  */
      while (!at (T_EOF) && !at (T_STR_END))
	next ();
      e->fmts.push_back ("");
      e->names.push_back ("");
      accept (T_STR_END);
      break;
    }
  return e;
}

Expr *
Parser::parse_struct_init (TypeRef *t, location_t l)
{
  Expr *e = new_expr (E_STRUCT_INIT, l);
  e->type = t;
  next (); /* { */
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  bool named = (name_like () && peek_kind () == T_COLON);
  if (at (T_RBRACE))
    named = true;
  if (at (T_ELLIPSIS))
    named = true;
  e->positional = !named;
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_COMMA) || accept (T_SEMI))
	continue;
      if (at (T_ELLIPSIS))
	{
	  next ();
	  e->c = parse_expr ();
	  continue;
	}
      if (named)
	{
	  location_t fl = loc ();
	  std::string n = take_name ();
	  /* Embedded qualified names like `Size: Size{}`. */
	  expect (T_COLON);
	  e->names.push_back (n);
	  Expr *v = parse_expr ();
	  if (!v)
	    v = new_expr (E_INT, fl);
	  e->args.push_back (v);
	}
      else
	{
	  e->args.push_back (parse_expr ());
	}
    }
  expect (T_RBRACE);
  no_struct_init_ = saved;
  return e;
}

Expr *
Parser::parse_map_lit (location_t l)
{
  /* Current token is `{'.  */
  Expr *e = new_expr (E_MAP_LIT, l);
  next ();
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_COMMA) || accept (T_SEMI))
	continue;
      if (at (T_ELLIPSIS))
	{
	  next ();
	  e->c = parse_expr ();
	  continue;
	}
      Expr *k = parse_expr ();
      expect (T_COLON);
      Expr *v = parse_expr ();
      e->args.push_back (k);
      e->rargs.push_back (v);
    }
  expect (T_RBRACE);
  no_struct_init_ = saved;
  return e;
}

/* Whether a fixed array literal of a given element type starts at the
   current `[': `[3]u64[7, 8, 9]', `[2][2]int[[1, 2], [3, 4]]' or
   `[..]f32[1, 2]', as with the official compiler, which takes the
   brackets after the type for values where the type is a builtin one or
   what they hold starts no type, and else for type arguments.  */

bool
Parser::typed_fixed_lit_ahead ()
{
  size_t i = pos_;
  int dims = 0;
  while (i < toks_.size () && toks_[i].kind == T_LBRACKET
	 && (dims == 0 || !toks_[i].nl_before))
    {
      if (i + 1 < toks_.size () && toks_[i + 1].kind == T_RBRACKET)
	return false;
      int depth = 0;
      bool comma = false;
      do
	{
	  TokKind k = toks_[i].kind;
	  if (k == T_LBRACKET || k == T_LPAREN || k == T_LBRACE)
	    depth++;
	  else if (k == T_RBRACKET || k == T_RPAREN || k == T_RBRACE)
	    depth--;
	  else if (k == T_COMMA && depth == 1)
	    comma = true;
	  else if (k == T_EOF)
	    return false;
	  i++;
	}
      while (i < toks_.size () && depth > 0);
      if (comma)
	return false;
      dims++;
    }
  if (!dims || i + 2 >= toks_.size () || toks_[i].kind != T_NAME
      || toks_[i].nl_before || toks_[i + 1].kind != T_LBRACKET
      || toks_[i + 1].nl_before)
    return false;
  /* `[2]map[string]int{}`: a type whose brackets are its own.  */
  if (toks_[i].val == "map" || toks_[i].val == "chan"
      || toks_[i].val == "thread")
    return false;
  if (is_builtin_type_name (toks_[i].val))
    return true;
  TokKind k = toks_[i + 2].kind;
  return k == T_INT || k == T_FLOAT || k == T_STRING || k == T_STR_BEGIN
	 || k == T_CHAR || k == K_IF || k == K_MATCH || k == T_MINUS
	 || k == K_TRUE || k == K_FALSE || k == T_DOT;
}

/* The fixed array literal of a given element type that starts at the
   current `[' (see typed_fixed_lit_ahead): an array literal of its type,
   a dimension written `..' having as many elements as are given.  */

Expr *
Parser::parse_typed_fixed_lit ()
{
  std::vector<TypeRef *> dims;
  while (at (T_LBRACKET))
    {
      TypeRef *t = new_typeref (TR_FIXED, loc ());
      next ();
      if (at (T_DOTDOT))
	next ();
      else
	t->size = parse_expr ();
      expect (T_RBRACKET);
      dims.push_back (t);
    }
  TypeRef *et = new_typeref (TR_NAME, loc ());
  et->name = take_name ();
  for (size_t d = dims.size (); d-- > 0;)
    {
      dims[d]->elem = et;
      et = dims[d];
    }
  Expr *e = parse_array_lit ();
  e->flag = true;
  e->type = et;
  return e;
}

Expr *
Parser::parse_array_lit ()
{
  location_t l = loc ();
  next (); /* [ */
  Expr *e = new_expr (E_ARRAY_LIT, l);
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  array_lit_++;
  while (!at (T_RBRACKET) && !at (T_EOF))
    {
      if (accept (T_COMMA) || accept (T_SEMI))
	continue;
      e->args.push_back (parse_expr ());
    }
  array_lit_--;
  no_struct_init_ = saved;
  expect (T_RBRACKET);
  if (at (T_NOT) && !cur ().nl_before)
    {
      next ();
      e->flag = true;	/* Fixed array literal.  */
    }
  return e;
}

void
Parser::parse_call_args (Expr *call)
{
  /* Current token is `('.  */
  next ();
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  Expr *trailing = nullptr;
  while (!at (T_RPAREN) && !at (T_EOF))
    {
      if (accept (T_COMMA) || accept (T_SEMI))
	continue;
      /* Trailing struct literal arguments: name: value.  */
      if (name_like () && peek_kind () == T_COLON && !peek ().nl_before)
	{
	  if (!trailing)
	    {
	      trailing = new_expr (E_STRUCT_INIT, loc ());
	      trailing->type = nullptr;
	      call->args.push_back (trailing);
	    }
	  trailing->names.push_back (cur ().val);
	  next ();
	  next ();
	  trailing->args.push_back (parse_expr ());
	  continue;
	}
      if (at (T_ELLIPSIS) && trailing)
	{
	  next ();
	  trailing->c = parse_expr ();
	  continue;
	}
      bool m = false, sh = false;
      if (at (K_MUT))
	{
	  next ();
	  m = true;
	}
      else if (at (K_SHARED) && !shared_name_p ())
	{
	  next ();
	  sh = true;
	}
      Expr *a;
      if (at (T_ELLIPSIS))
	{
	  location_t sl = loc ();
	  next ();
	  a = new_expr (E_SPREAD, sl);
	  a->a = parse_expr ();
	}
      else
	a = parse_expr ();
      if (m)
	a->is_mut = true;
      if (sh)
	a->is_shared = true;
      call->args.push_back (a);
    }
  no_struct_init_ = saved;
  expect (T_RPAREN);
}

Expr *
Parser::parse_or_block (Expr *e)
{
  /* Current token is `or'.  */
  location_t l = loc ();
  next ();
  Expr *o = new_expr (E_OR, l);
  o->a = e;
  o->or_kind = OR_BLOCK;
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  o->block = parse_block ();
  no_struct_init_ = saved;
  return o;
}

Expr *
Parser::parse_postfix (Expr *e, bool stop_or)
{
  while (true)
    {
      location_t l = loc ();
      switch (kind ())
	{
	case T_DOT:
	  {
	    /* `.name:` on a line of its own is the next key of a map
	       literal, an enum value, not a method of this one.  */
	    if (cur ().nl_before && peek_kind () == T_NAME
		&& peek_kind (2) == T_COLON)
	      return e;
	    /* In an array literal, ` .name` apart from what precedes it is
	       the next element, an enum value, as in `[Animal.cat .dog]`,
	       as with the official compiler.  */
	    if (array_lit_ > 0 && pos_ > 0 && peek_kind () == T_NAME
		&& !peek ().nl_before
		&& LOCATION_LINE (cur ().loc)
		   == LOCATION_LINE (toks_[pos_ - 1].loc))
	      {
		const Token &pt = toks_[pos_ - 1];
		size_t len = pt.kind == T_NAME || pt.kind == T_INT
			     ? pt.val.size ()
			     : pt.kind == T_RPAREN || pt.kind == T_RBRACKET
			       ? 1 : 0;
		if (len && (size_t) LOCATION_COLUMN (cur ().loc)
			   > (size_t) LOCATION_COLUMN (pt.loc) + len)
		  return e;
	      }
	    next ();
	    if (at (T_DOLLAR))
	      {
		/* a.$method / a.$(expr) */
		next ();
		Expr *s = new_expr (E_COMPTIME_SELECTOR, l);
		s->a = e;
		if (at (T_LPAREN))
		  {
		    next ();
		    s->b = parse_expr ();
		    expect (T_RPAREN);
		  }
		else
		  s->name = take_name ();
		e = s;
		continue;
	      }
	    Expr *s = new_expr (E_SELECTOR, l);
	    s->a = e;
	    s->loc = loc ();
	    s->name = e->kind == E_IDENT && e->name == "C" ? take_c_name ()
							   : take_name ();
	    if (at (T_LBRACKET) && !cur ().nl_before
		&& (looks_like_generic_args () || looks_like_type_args_value ()))
	      {
		next ();
		while (!at (T_RBRACKET) && !at (T_EOF))
		  {
		    s->targs.push_back (parse_type_arg ());
		    if (!accept (T_COMMA))
		      break;
		  }
		expect (T_RBRACKET);
	      }
	    e = s;
	    /* mod.Type{...} struct init, and C.name{...}, whose C struct
	       may have a lower case name, like C.tm.  As with the official
	       compiler, a file that is not @[generated] itself writes none
	       of a type with such a name that takes no type arguments.  */
	    if (at (T_LBRACE) && s->a->kind == E_IDENT
		&& (!cur ().nl_before
		    || (no_struct_init_ == 0 && is_upper_name (s->name)))
		&& (is_upper_name (s->name) || s->a->name == "C")
		&& (ISUPPER (s->name[0]) || s->a->name == "C"
		    || !s->targs.empty ()
		    || (fu_ && find_attr (fu_->module_attrs, "generated")))
		&& looks_like_struct_init ())
	      {
		TypeRef *t = new_typeref (TR_NAME, s->a->loc);
		t->mod = s->a->name;
		t->name = s->name;
		t->args = s->targs;
		e = parse_struct_init (t, s->a->loc);
	      }
	    continue;
	  }
	case T_LPAREN:
	  {
	    /* The arguments of a call may start on the next line in the
	       initializer of a constant, where no statement can follow, as
	       with the official compiler.  */
	    if (cur ().nl_before
		&& !(const_value_
		     && (e->kind == E_IDENT || e->kind == E_SELECTOR)))
	      return e;
	    Expr *c = new_expr (E_CALL, l);
	    c->a = e;
	    c->loc = e->loc;
	    if (e->kind == E_IDENT || e->kind == E_SELECTOR)
	      {
		c->targs = e->targs;
		e->targs.clear ();
	      }
	    parse_call_args (c);
	    e = c;
	    continue;
	  }
	case T_LBRACKET:
	case T_HASH_LBRACKET:
	  {
	    if (cur ().nl_before)
	      return e;
	    if (at (T_LBRACKET) && (e->kind == E_IDENT || e->kind == E_SELECTOR)
		&& (looks_like_generic_args () || looks_like_type_args_value ()))
	      {
		next ();
		while (!at (T_RBRACKET) && !at (T_EOF))
		  {
		    e->targs.push_back (parse_type_arg ());
		    if (!accept (T_COMMA))
		      break;
		  }
		expect (T_RBRACKET);
		if (at (T_LBRACE) && e->kind == E_IDENT
		    && is_upper_name (e->name))
		  {
		    TypeRef *t = new_typeref (TR_NAME, e->loc);
		    t->name = e->name;
		    t->args = e->targs;
		    e = parse_struct_init (t, e->loc);
		  }
		continue;
	      }
	    bool gated = at (T_HASH_LBRACKET);
	    next ();
	    Expr *ix = new_expr (E_INDEX, l);
	    ix->a = e;
	    ix->flag = gated;
	    int saved = no_struct_init_;
	    no_struct_init_ = 0;
	    /* An index, a range `a..b` (either side optional), or several
	       of them for an overloaded [] taking []SliceIndex.  */
	    auto part = [&] () -> Expr * {
	      Expr *lo = nullptr;
	      if (!at (T_DOTDOT))
		{
		  lo = parse_expr ();
		  if (!at (T_DOTDOT))
		    return lo;
		}
	      location_t rl = loc ();
	      next ();
	      Expr *r = new_expr (E_RANGE, rl);
	      r->a = lo;
	      if (!at (T_RBRACKET) && !at (T_COMMA))
		r->b = parse_expr ();
	      return r;
	    };
	    ix->b = part ();
	    while (accept (T_COMMA))
	      ix->args.push_back (part ());
	    no_struct_init_ = saved;
	    expect (T_RBRACKET);
	    e = ix;
	    continue;
	  }
	case K_AS:
	  {
	    if (cur ().nl_before)
	      return e;
	    next ();
	    Expr *a = new_expr (E_AS, l);
	    a->a = e;
	    a->type = parse_type ();
	    if (at (T_DOT) && a->type->kind == TR_NAME && !cur ().nl_before
		&& peek_kind () == T_NAME && is_upper_name (peek ().val))
	      {
		next ();
		a->name = take_name ();
	      }
	    e = a;
	    continue;
	  }
	case T_INC:
	case T_DEC:
	  if (cur ().nl_before)
	    return e;
	  {
	    Expr *p = new_expr (E_POSTFIX, l);
	    p->op = kind ();
	    p->a = e;
	    next ();
	    e = p;
	    continue;
	  }
	case K_OR:
	  if (stop_or)
	    return e;
	  if (peek_kind () == T_LBRACE)
	    {
	      e = parse_or_block (e);
	      continue;
	    }
	  return e;
	case T_QUESTION:
	  if (cur ().nl_before || stop_or)
	    return e;
	  {
	    next ();
	    Expr *o = new_expr (E_OR, l);
	    o->a = e;
	    o->or_kind = OR_PROPAGATE_OPT;
	    e = o;
	    continue;
	  }
	case T_NOT:
	  if (cur ().nl_before || stop_or)
	    return e;
	  /* `!` after a call/index/selector propagates a result.  It must
	     not be followed by something that makes it a prefix `!`.  */
	  if (e->kind == E_CALL || e->kind == E_INDEX || e->kind == E_SELECTOR
	      || e->kind == E_IDENT || e->kind == E_PREFIX || e->kind == E_PAREN
	      || e->kind == E_COMPTIME_CALL || e->kind == E_COMPTIME_SELECTOR)
	    {
	      next ();
	      Expr *o = new_expr (E_OR, l);
	      o->a = e;
	      o->or_kind = OR_PROPAGATE_RES;
	      e = o;
	      continue;
	    }
	  return e;
	default:
	  return e;
	}
    }
}

Expr *
Parser::parse_if_expr (bool is_comptime)
{
  Expr *e = new_expr (E_IF, loc ());
  e->is_comptime = is_comptime;
  while (true)
    {
      IfBranch br;
      br.loc = loc ();
      next (); /* if */
      no_struct_init_++;
      /* If guard: `if x := opt {` / `if a, b := f() {` /
	 `if mut x := ...`.  */
      size_t save = pos_;
      bool guard = false;
      if (!is_comptime)
	{
	  std::vector<std::string> vars;
	  std::vector<bool> muts;
	  std::vector<location_t> locs;
	  while (true)
	    {
	      bool m = accept (K_MUT);
	      bool is_shared = !m && shared_name_p ();
	      if (!at (T_NAME) && !is_shared)
		break;
	      vars.push_back (is_shared ? "shared" : cur ().val);
	      muts.push_back (m);
	      locs.push_back (loc ());
	      next ();
	      if (accept (T_COMMA))
		continue;
	      if (at (T_DECL_ASSIGN))
		{
		  next ();
		  guard = true;
		}
	      break;
	    }
	  if (guard)
	    {
	      br.is_guard = true;
	      br.guard_vars = vars;
	      br.guard_mut = muts;
	      br.guard_locs = locs;
	    }
	  else
	    pos_ = save;
	}
      br.cond = parse_expr ();
      if (is_comptime && accept (T_QUESTION))
	{
	  Expr *q = new_expr (E_OR, br.cond->loc);
	  q->a = br.cond;
	  q->or_kind = OR_PROPAGATE_OPT;
	  br.cond = q;
	}
      no_struct_init_--;
      br.body = parse_block ();
      e->ifs.push_back (br);
      bool has_else = is_comptime ? (at (T_DOLLAR) && peek_kind () == K_ELSE)
				  : at (K_ELSE);
      if (!has_else)
	break;
      if (is_comptime)
	next ();
      next (); /* else */
      if (is_comptime ? (at (T_DOLLAR) && peek_kind () == K_IF) : at (K_IF))
	{
	  if (is_comptime)
	    next ();
	  continue;
	}
      IfBranch eb;
      eb.loc = loc ();
      eb.body = parse_block ();
      e->ifs.push_back (eb);
      break;
    }
  return e;
}

/* One pattern of a branch of a match, of BR: an expression, a type or a
   range `a...b`.  Types such as `[]int`, `&Foo`, `?int` and `map[K]V`
   are parsed as types.  */

Expr *
Parser::parse_match_pattern (MatchBranch &br)
{
  Expr *p;
  location_t pl = loc ();
  if (at (T_LBRACKET) || at (T_QUESTION) || at (K_FN)
      || (at (T_AMP) && peek_kind () == T_NAME
	  && is_upper_name (peek ().val))
      /* `&&T`, of a reference to a reference.  */
      || (at (T_AND) && peek_kind () == T_NAME
	  && is_upper_name (peek ().val))
      || (at (T_AMP) && peek_kind () == T_AMP && pos_ + 2 < toks_.size ()
	  && toks_[pos_ + 2].kind == T_NAME
	  && is_upper_name (toks_[pos_ + 2].val))
      || (at (T_NAME) && cur ().val == "map"
	  && peek_kind () == T_LBRACKET)
      || (at (T_NAME) && cur ().val == "chan")
      || (at (T_NAME) && cur ().val == "thread"))
    {
      if (at (T_LBRACKET) && peek_kind () != T_RBRACKET)
	{
	  /* Could be an array literal pattern [1, 2] or a fixed array type
	     [3]int.  */
	  size_t i = pos_ + 1;
	  int depth = 1;
	  while (i < toks_.size () && depth > 0)
	    {
	      if (toks_[i].kind == T_LBRACKET)
		depth++;
	      else if (toks_[i].kind == T_RBRACKET)
		depth--;
	      i++;
	    }
	  if (i < toks_.size () && (toks_[i].kind == T_NAME
				    || toks_[i].kind == T_LBRACKET
				    || toks_[i].kind == T_AMP)
	      && !toks_[i].nl_before)
	    {
	      p = new_expr (E_TYPE, pl);
	      p->type = parse_type ();
	    }
	  else
	    p = parse_expr ();
	}
      else
	{
	  p = new_expr (E_TYPE, pl);
	  p->type = parse_type ();
	}
    }
  else
    {
      no_struct_init_ += 1000;
      p = parse_expr ();
      no_struct_init_ -= 1000;
    }
  /* Named variant payload binding: Expr.Count(n).  */
  if (p && p->kind == E_CALL && p->args.size () == 1
      && p->args[0]->kind == E_IDENT && p->a
      && (p->a->kind == E_SELECTOR))
    {
      br.bind_name = p->args[0]->name;
      p = p->a;
    }
  if (at (T_ELLIPSIS))
    {
      location_t rl = loc ();
      next ();
      Expr *r = new_expr (E_RANGE, rl);
      r->a = p;
      r->flag = true;
      no_struct_init_++;
      r->b = parse_expr ();
      no_struct_init_--;
      p = r;
    }
  return p;
}

Expr *
Parser::parse_match_expr ()
{
  Expr *e = new_expr (E_MATCH, loc ());
  next (); /* match */
  no_struct_init_++;
  e->a = parse_expr ();
  no_struct_init_--;
  expect (T_LBRACE);
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI) || accept (T_COMMA))
	continue;
      MatchBranch br;
      br.loc = loc ();
      if (at (K_ELSE))
	{
	  next ();
	  br.is_else = true;
	  br.body = parse_block ();
	  e->matches.push_back (br);
	  continue;
	}
      while (true)
	{
	  br.patterns.push_back (parse_match_pattern (br));
	  if (accept (T_COMMA))
	    continue;
	  break;
	}
      br.body = parse_block ();
      e->matches.push_back (br);
    }
  expect (T_RBRACE);
  return e;
}

/* A compile-time match, the current token its `match': an E_MATCH of the
   subject and the branches, the last of which may be `$else'.  */

Expr *
Parser::parse_comptime_match ()
{
  Expr *e = new_expr (E_MATCH, loc ());
  next (); /* match */
  no_struct_init_++;
  e->a = parse_expr ();
  no_struct_init_--;
  expect (T_LBRACE);
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI) || accept (T_COMMA))
	continue;
      MatchBranch br;
      br.loc = loc ();
      if (at (T_DOLLAR) && peek_kind () == K_ELSE)
	{
	  next ();
	  next ();
	  br.is_else = true;
	}
      else
	while (true)
	  {
	    br.patterns.push_back (parse_match_pattern (br));
	    if (!accept (T_COMMA))
	      break;
	  }
      br.body = parse_block ();
      e->matches.push_back (br);
    }
  expect (T_RBRACE);
  return e;
}

/* The condition under which the compile-time match of SUBJECT takes its
   branch BR: `SUBJECT in [patterns]', which the evaluation of compile-time
   conditions takes as a test of types or of values.  */

Expr *
Parser::comptime_match_cond (Expr *subject, MatchBranch &br)
{
  Expr *list = new_expr (E_ARRAY_LIT, br.loc);
  list->args = br.patterns;
  Expr *c = new_expr (E_INFIX, br.loc);
  c->op = K_IN;
  c->a = subject;
  c->b = list;
  return c;
}

/* A type argument: a type, or a literal of one that stands for it.  */

TypeRef *
Parser::parse_type_arg ()
{
  TypeRef *t = parse_type ();
  if (accept (T_LBRACE))
    {
      skip_braced ();
      expect (T_RBRACE);
    }
  return t;
}

/* Skip the tokens up to the `}' that closes the block just opened.  */

void
Parser::skip_braced ()
{
  int depth = 1;
  while (!at (T_EOF))
    {
      if (at (T_LBRACE))
	depth++;
      else if (at (T_RBRACE) && --depth == 0)
	break;
      next ();
    }
}

Expr *
Parser::parse_select_expr ()
{
  Expr *e = new_expr (E_SELECT, loc ());
  next (); /* select */
  expect (T_LBRACE);
  while (!at (T_RBRACE) && !at (T_EOF))
    {
      if (accept (T_SEMI))
	continue;
      SelectBranch br;
      br.loc = loc ();
      if (at (K_ELSE))
	{
	  next ();
	  br.is_else = true;
	  br.body = parse_block ();
	  e->selects.push_back (br);
	  continue;
	}
      no_struct_init_++;
      Stmt *s = parse_simple_stmt ();
      no_struct_init_--;
      /* A plain expression that is not a channel operation is a
	 timeout.  */
      if (s->kind == S_EXPR
	  && !(s->expr->kind == E_PREFIX && s->expr->op == T_ARROW)
	  && !(s->expr->kind == E_INFIX && s->expr->op == T_ARROW))
	br.timeout = s->expr;
      else
	br.stmt = s;
      br.body = parse_block ();
      e->selects.push_back (br);
    }
  expect (T_RBRACE);
  /* As in the official compiler, a select waits for a time or not at
     all.  */
  const SelectBranch *els = nullptr, *tmo = nullptr;
  for (const SelectBranch &br : e->selects)
    {
      if (br.is_else && !els)
	els = &br;
      if (br.timeout && !tmo)
	tmo = &br;
    }
  if (els && tmo)
    error_at (els->loc, "a timeout and %<else%> are mutually exclusive "
		       "%<select%> branches");
  return e;
}

Expr *
Parser::parse_fn_lit ()
{
  location_t l = loc ();
  FnDecl *fd = new FnDecl ();
  fd->loc = l;
  fd->is_anon = true;
  fd->file = fu_;
  fd->name = "anon";
  next (); /* fn */
  /* `fn [T](...)`: type parameters without captures.  Captured
     variables are never capitalised.  */
  if (at (T_LBRACKET) && peek_kind () == T_NAME
      && is_upper_name (peek ().val))
    parse_generic_params (fd->generic_params, nullptr);
  else if (at (T_LBRACKET))
    {
      /* Captures.  */
      next ();
      while (!at (T_RBRACKET) && !at (T_EOF))
	{
	  Capture c;
	  c.loc = loc ();
	  if (accept (K_MUT))
	    c.is_mut = true;
	  else if (accept (K_SHARED))
	    c.is_shared = true;
	  else if (accept (K_ATOMIC))
	    c.is_atomic = true;
	  c.name = take_name ();
	  fd->captures.push_back (c);
	  if (!accept (T_COMMA))
	    break;
	}
      expect (T_RBRACKET);
      /* `fn [captures] [T](...)`.  */
      if (at (T_LBRACKET))
	parse_generic_params (fd->generic_params, nullptr);
    }
  parse_params (fd->sig, true);
  fd->sig.ret = parse_return_type ();
  int saved = no_struct_init_;
  no_struct_init_ = 0;
  fd->body = parse_block ();
  no_struct_init_ = saved;
  Expr *e = new_expr (E_FN_LIT, l);
  e->fn = fd;
  return e;
}

Expr *
Parser::parse_lambda ()
{
  location_t l = loc ();
  Expr *e = new_expr (E_LAMBDA, l);
  if (at (T_OR))
    next ();	/* || - no parameters.  */
  else
    {
      next (); /* | */
      while (!at (T_PIPE) && !at (T_EOF))
	{
	  e->names_mut.push_back (accept (K_MUT));
	  e->names.push_back (take_name ());
	  if (!accept (T_COMMA))
	    break;
	}
      expect (T_PIPE);
    }
  e->a = parse_expr ();
  return e;
}

Expr *
Parser::parse_comptime_expr ()
{
  location_t l = loc ();
  next (); /* $ */
  if (at (K_IF))
    return parse_if_expr (true);
  /* `$typeof(x)`, `$sizeof(x)`, `$isreftype(x)`, `$__offsetof(T, f)` and
     `$dump(x)`: the same as without `$`, as with the official compiler.  */
  if (at (K_TYPEOF) || at (K_SIZEOF) || at (K_ISREFTYPE) || at (K_OFFSETOF)
      || at (K_DUMP))
    return parse_primary ();
  if (at (K_MATCH))
    {
      /* A compile-time match as a compile-time if.  */
      Expr *m = parse_comptime_match ();
      Expr *e = new_expr (E_IF, m->loc);
      e->is_comptime = true;
      for (auto &br : m->matches)
	{
	  IfBranch ib;
	  ib.loc = br.loc;
	  ib.body = br.body;
	  if (!br.is_else)
	    ib.cond = comptime_match_cond (m->a, br);
	  e->ifs.push_back (ib);
	  if (br.is_else)
	    break;
	}
      return e;
    }
  Expr *e = new_expr (E_COMPTIME_CALL, l);
  e->name = take_name ();
  if (at (T_LPAREN))
    {
      next ();
      while (!at (T_RPAREN) && !at (T_EOF))
	{
	  /* A type, or a compile-time type expression such as
	     T.pointee_type or field.typ.  */
	  bool type_expr = at (T_NAME) && peek_kind () == T_DOT
			   && peek_kind (2) == T_NAME
			   && !is_upper_name (peek (2).val);
	  if (type_start () && !type_expr
	      && (e->name == "zero" || e->name == "new"))
	    {
	      location_t tl = loc ();
	      Expr *t = new_expr (E_TYPE, tl);
	      t->type = parse_type ();
	      /* `$zero([]T{})`: of the value of an initializer.  */
	      if (at (T_LBRACE) && !cur ().nl_before
		  && (t->type->kind == TR_ARRAY || t->type->kind == TR_MAP
		      || t->type->kind == TR_FIXED))
		{
		  t = parse_struct_init (t->type, tl);
		  if (t->type->kind == TR_ARRAY || t->type->kind == TR_FIXED)
		    t->kind = E_ARRAY_INIT;
		}
	      e->args.push_back (t);
	    }
	  else
	    e->args.push_back (parse_expr ());
	  if (!accept (T_COMMA))
	    break;
	}
      expect (T_RPAREN);
    }
  return e;
}

Expr *
Parser::parse_primary ()
{
  location_t l = loc ();
  switch (kind ())
    {
    case T_INT:
      {
	Expr *e = new_expr (E_INT, l);
	e->name = cur ().val;
	next ();
	return e;
      }
    case T_FLOAT:
      {
	Expr *e = new_expr (E_FLOAT, l);
	e->name = cur ().val;
	next ();
	return e;
      }
    case T_STRING:
    case T_STR_BEGIN:
      return parse_string ();
    case T_CHAR:
      {
	Expr *e = new_expr (E_CHAR, l);
	e->name = cur ().val;
	next ();
	return e;
      }
    case K_TRUE:
    case K_FALSE:
      {
	Expr *e = new_expr (E_BOOL, l);
	e->flag = at (K_TRUE);
	next ();
	return e;
      }
    case K_NONE:
      next ();
      return new_expr (E_NONE, l);
    case K_NIL:
      next ();
      return new_expr (E_NIL, l);
    case T_AT_NAME:
      {
	Expr *e = new_expr (E_AT, l);
	e->name = cur ().val;
	next ();
	return e;
      }
    case T_LPAREN:
      {
	next ();
	int saved = no_struct_init_;
	no_struct_init_ = 0;
	Expr *e = new_expr (E_PAREN, l);
	e->a = parse_expr ();
	if (at (T_COMMA))
	  {
	    /* A parenthesized tuple (only valid in a few places).  */
	    Expr *t = new_expr (E_TUPLE, l);
	    t->args.push_back (e->a);
	    while (accept (T_COMMA))
	      t->args.push_back (parse_expr ());
	    e->a = t;
	  }
	no_struct_init_ = saved;
	expect (T_RPAREN);
	return e;
      }
    case T_LBRACKET:
      {
	/* `[]T{...}`, `[]T(x)`, `[N]T{}` or an array literal.  As V's
	   documentation has it, `&&` separated by whitespace from `[]` or
	   what follows it is a logical AND, and `&` separated on both
	   sides a binary one, after an empty array literal.  */
	bool and_op = false;
	if (peek_kind () == T_RBRACKET
	    && (peek_kind (2) == T_AND || peek_kind (2) == T_AMP))
	  {
	    int len = peek_kind (2) == T_AND ? 2 : 1;
	    location_t rb = peek ().loc, op = peek (2).loc;
	    location_t nx = peek (3).loc;
	    bool space_before = LOCATION_LINE (op) != LOCATION_LINE (rb)
				|| LOCATION_COLUMN (op)
				   != LOCATION_COLUMN (rb) + 1;
	    bool space_after = LOCATION_LINE (nx) != LOCATION_LINE (op)
			       || LOCATION_COLUMN (nx)
				  != LOCATION_COLUMN (op) + len;
	    and_op = peek_kind (2) == T_AND ? space_before || space_after
					    : space_before && space_after;
	  }
	if (peek_kind () == T_RBRACKET
	    && (peek (2).nl_before || and_op
		|| !(peek_kind (2) == T_NAME || peek_kind (2) == T_AMP
		     || peek_kind (2) == T_AND || peek_kind (2) == T_LBRACKET
		     || peek_kind (2) == T_QUESTION || peek_kind (2) == K_FN
		     || peek_kind (2) == K_SHARED || peek_kind (2) == T_LPAREN
		     || peek_kind (2) == T_NOT
		     || (peek_kind (2) == K_TYPEOF
			 && peek_kind (3) == T_LPAREN))))
	  {
	    /* `[]`: an empty array literal.  */
	    next ();
	    next ();
	    return new_expr (E_ARRAY_LIT, l);
	  }
	if (peek_kind () == T_RBRACKET)
	  {
	    TypeRef *t = parse_type ();
	    if (at (T_LBRACE) && !cur ().nl_before)
	      {
		Expr *e = parse_struct_init (t, l);
		e->kind = E_ARRAY_INIT;
		return e;
	      }
	    Expr *e = new_expr (E_TYPE, l);
	    e->type = t;
	    return e;
	  }
	if (typed_fixed_lit_ahead ())
	  return parse_typed_fixed_lit ();
	/* Fixed array type? `[N]T{` / `[N]T(`.  */
	{
	  size_t i = pos_ + 1;
	  int depth = 1;
	  bool comma = false;
	  while (i < toks_.size () && depth > 0)
	    {
	      if (toks_[i].kind == T_LBRACKET || toks_[i].kind == T_LPAREN
		  || toks_[i].kind == T_LBRACE)
		depth++;
	      else if (toks_[i].kind == T_RBRACKET || toks_[i].kind == T_RPAREN
		       || toks_[i].kind == T_RBRACE)
		depth--;
	      else if (toks_[i].kind == T_COMMA && depth == 1)
		comma = true;
	      else if (toks_[i].kind == T_EOF)
		break;
	      i++;
	    }
	  if (!comma && i < toks_.size () && !toks_[i].nl_before
	      && (toks_[i].kind != T_LBRACKET || type_then_brace (pos_))
	      && ((toks_[i].kind == T_NAME
		   && (is_builtin_type_name (toks_[i].val)
		       || is_upper_name (toks_[i].val)
		       || (toks_[i].val == "map"
			   && toks_[i + 1].kind == T_LBRACKET)
		       /* `[3]chan int{}`.  */
		       || (toks_[i].val == "chan" && i + 1 < toks_.size ()
			   && !toks_[i + 1].nl_before
			   && (toks_[i + 1].kind == T_NAME
			       || toks_[i + 1].kind == T_AMP
			       || toks_[i + 1].kind == T_AND
			       || toks_[i + 1].kind == T_LBRACKET
			       || toks_[i + 1].kind == T_QUESTION
			       || toks_[i + 1].kind == K_FN))
		       || toks_[i + 1].kind == T_DOT))
		  || toks_[i].kind == T_AMP || toks_[i].kind == T_LBRACKET
		  || toks_[i].kind == T_QUESTION
		  || (toks_[i].kind == K_FN)
		  /* `[N]&&T{}`, with `&&` attached on both sides.  */
		  || (toks_[i].kind == T_AND && i + 1 < toks_.size ()
		      && LOCATION_LINE (toks_[i].loc)
			 == LOCATION_LINE (toks_[i - 1].loc)
		      && LOCATION_COLUMN (toks_[i].loc)
			 == LOCATION_COLUMN (toks_[i - 1].loc) + 1
		      && LOCATION_LINE (toks_[i + 1].loc)
			 == LOCATION_LINE (toks_[i].loc)
		      && LOCATION_COLUMN (toks_[i + 1].loc)
			 == LOCATION_COLUMN (toks_[i].loc) + 2)))
	    {
	      TypeRef *t = parse_type ();
	      if (at (T_LBRACE) && !cur ().nl_before)
		{
		  Expr *e = parse_struct_init (t, l);
		  e->kind = E_ARRAY_INIT;
		  return e;
		}
	      Expr *e = new_expr (E_TYPE, l);
	      e->type = t;
	      return e;
	    }
	}
	return parse_array_lit ();
      }
    case T_LBRACE:
      return parse_map_lit (l);
    case T_DOT:
      {
	/* Enum shorthand .name  */
	next ();
	Expr *e = new_expr (E_ENUM_VAL, l);
	e->name = take_name ();
	return e;
      }
    case T_QUESTION:
    case T_NOT:
      {
	/* ?int(none) style casts / ?T{} */
	TypeRef *t = parse_type ();
	if (at (T_LBRACE) && !cur ().nl_before)
	  return parse_struct_init (t, l);
	Expr *e = new_expr (E_TYPE, l);
	e->type = t;
	return e;
      }
    case K_FN:
      if (peek_kind () == T_LPAREN || peek_kind () == T_LBRACKET)
	{
	  /* Anonymous function, or a fn type in a cast.  */
	  return parse_fn_lit ();
	}
      break;
    case T_PIPE:
    case T_OR:
      return parse_lambda ();
    case K_IF:
      return parse_if_expr (false);
    case K_MATCH:
      /* `match(...)`, with no space, calls a function named match.  */
      if (peek_kind () == T_LPAREN
	  && LOCATION_LINE (peek ().loc) == LOCATION_LINE (l)
	  && LOCATION_COLUMN (peek ().loc) == LOCATION_COLUMN (l) + 5)
	{
	  Expr *e = new_expr (E_IDENT, l);
	  e->name = "match";
	  next ();
	  return e;
	}
      return parse_match_expr ();
    case K_SELECT:
      /* As `match(...)`, `select(...)` calls a function named select.  */
      if (peek_kind () == T_LPAREN
	  && LOCATION_LINE (peek ().loc) == LOCATION_LINE (l)
	  && LOCATION_COLUMN (peek ().loc) == LOCATION_COLUMN (l) + 6)
	{
	  Expr *e = new_expr (E_IDENT, l);
	  e->name = "select";
	  next ();
	  return e;
	}
      return parse_select_expr ();
    case K_LOCK:
    case K_RLOCK:
      if (keyword_call_p ())
	{
	  toks_[pos_].kind = T_NAME;
	  return parse_primary ();
	}
      {
	Stmt *s = parse_lock_stmt ();
	return s->expr;
      }
    case K_UNSAFE:
      {
	next ();
	Expr *e = new_expr (E_UNSAFE, l);
	in_unsafe_++;
	int saved = no_struct_init_;
	e->block = parse_block ();
	no_struct_init_ = saved;
	in_unsafe_--;
	return e;
      }
    case K_TYPEOF:
    case K_SIZEOF:
    case K_ISREFTYPE:
      {
	ExprKind k = at (K_TYPEOF) ? E_TYPEOF
		     : at (K_SIZEOF) ? E_SIZEOF : E_ISREFTYPE;
	next ();
	Expr *e = new_expr (k, l);
	if (at (T_LBRACKET))
	  {
	    /* typeof[T]() / sizeof[T]()  */
	    next ();
	    e->type = parse_type ();
	    expect (T_RBRACKET);
	    expect (T_LPAREN);
	    expect (T_RPAREN);
	    return e;
	  }
	expect (T_LPAREN);
	/* Either a type or an expression.  `array`, which is no type
	   alone, is a variable in typeof, as with the official compiler.  */
	if (k == E_TYPEOF && at (T_NAME) && cur ().val == "array"
	    && peek_kind () == T_RPAREN)
	  e->a = parse_expr ();
	else if (definitely_type_at (pos_))
	  e->type = parse_type ();
	else
	  e->a = parse_expr ();
	expect (T_RPAREN);
	return e;
      }
    case K_OFFSETOF:
      {
	next ();
	Expr *e = new_expr (E_OFFSETOF, l);
	expect (T_LPAREN);
	e->type = parse_type ();
	expect (T_COMMA);
	e->name = take_name ();
	expect (T_RPAREN);
	return e;
      }
    case K_DUMP:
      {
	next ();
	Expr *e = new_expr (E_DUMP, l);
	/* dump shows the source text of its argument.  */
	size_t start = cur ().end;
	expect (T_LPAREN);
	e->a = parse_expr ();
	size_t stop = cur ().end ? cur ().end - 1 : 0;
	if (const std::string *text = fu_ ? source_text (fu_->path) : nullptr)
	  if (stop >= start && stop <= text->size ())
	    {
	      std::string s = text->substr (start, stop - start);
	      size_t b = s.find_first_not_of (" \t\r\n");
	      size_t z = s.find_last_not_of (" \t\r\n");
	      if (b != std::string::npos)
		e->name = s.substr (b, z - b + 1);
	    }
	expect (T_RPAREN);
	return e;
      }
    case K_LIKELY:
    case K_UNLIKELY:
      {
	Expr *e = new_expr (E_LIKELY, l);
	e->flag = at (K_LIKELY);
	next ();
	expect (T_LPAREN);
	e->a = parse_expr ();
	expect (T_RPAREN);
	return e;
      }
    case K_SPAWN:
    case K_GO:
      {
	Expr *e = new_expr (E_SPAWN, l);
	e->flag = at (K_GO);
	next ();
	e->a = parse_expr ();
	return e;
      }
    case T_DOLLAR:
      return parse_comptime_expr ();
    case T_ELLIPSIS:
      {
	next ();
	Expr *e = new_expr (E_SPREAD, l);
	e->a = parse_expr ();
	return e;
      }
    case K_STRUCT:
    case K_UNION:
      {
	/* Anonymous struct/union literal: struct { a: 1 }; or of a given
	   anonymous type: struct { a int }{}.  */
	if (peek_kind () == T_LBRACE && pos_ + 3 < toks_.size ()
	    && ((toks_[pos_ + 2].kind == T_NAME
		 && toks_[pos_ + 3].kind != T_COLON)
		|| (type_fn_ && (toks_[pos_ + 2].kind == K_PUB
				 || toks_[pos_ + 2].kind == K_MUT))))
	  {
	    TypeRef *t = parse_type ();
	    if (type_fn_ && (!at (T_LBRACE) || cur ().nl_before))
	      {
		Expr *e = new_expr (E_TYPE, l);
		e->type = t;
		return e;
	      }
	    if (!at (T_LBRACE))
	      {
		error (l, "expected '{'");
		return new_expr (E_INT, l);
	      }
	    return parse_struct_init (t, l);
	  }
	bool is_union = at (K_UNION);
	next ();
	TypeRef *t = new_typeref (is_union ? TR_ANON_UNION : TR_ANON_STRUCT,
				  l);
	t->anon = nullptr;
	if (!at (T_LBRACE))
	  {
	    error (l, "expected '{'");
	    return new_expr (E_INT, l);
	  }
	return parse_struct_init (t, l);
      }
    case K_SHARED:
      if (shared_name_p ())
	{
	  toks_[pos_].kind = T_NAME;
	  return parse_primary ();
	}
      /* Fall through.  */
    case K_ATOMIC:
      {
	TypeRef *t = parse_type ();
	Expr *e = new_expr (E_TYPE, l);
	e->type = t;
	return e;
      }
    default:
      break;
    }

  if (at (T_NAME) || tok_is_keyword (kind ()))
    {
      if (tok_is_keyword (kind ()) && !at (K_MODULE) && !at (K_TYPE))
	{
	  error_at (l, "unexpected %qs", tok_kind_name (kind ()));
	  errors_++;
	  next ();
	  return new_expr (E_INT, l);
	}
      std::string n = cur ().val;
      if (n == "map" && peek_kind () == T_LBRACKET)
	{
	  TypeRef *t = parse_type ();
	  if (at (T_LBRACE) && !cur ().nl_before)
	    {
	      Expr *e = parse_map_lit (l);
	      e->type = t;
	      return e;
	    }
	  Expr *e = new_expr (E_TYPE, l);
	  e->type = t;
	  return e;
	}
      if (n == "chan" && (peek_kind () == T_NAME || peek_kind () == T_AMP
			  || peek_kind () == T_AND || peek_kind () == T_LBRACKET
			  || tok_is_keyword (peek_kind ())))
	{
	  TypeRef *t = parse_type ();
	  if (at (T_LBRACE) && !cur ().nl_before)
	    {
	      Expr *e = parse_struct_init (t, l);
	      e->kind = E_CHAN_INIT;
	      return e;
	    }
	  Expr *e = new_expr (E_TYPE, l);
	  e->type = t;
	  return e;
	}
      if (n == "thread" && !peek ().nl_before
	  && (peek_kind () == T_NAME || peek_kind () == T_QUESTION
	      || peek_kind () == T_NOT))
	{
	  Expr *e = new_expr (E_TYPE, l);
	  e->type = parse_type ();
	  return e;
	}
      /* __addr(x), which is &x.  */
      if (n == "__addr" && peek_kind () == T_LPAREN && !peek ().nl_before)
	{
	  if (!in_unsafe_)
	    error_at (l, "%<__addr%> is only allowed in %<unsafe%> code");
	  next ();
	  next ();
	  int saved = no_struct_init_;
	  no_struct_init_ = 0;
	  Expr *e = new_expr (E_PREFIX, l);
	  e->op = T_AMP;
	  e->a = parse_expr ();
	  no_struct_init_ = saved;
	  expect (T_RPAREN);
	  Expr *p = new_expr (E_PAREN, l);
	  p->a = e;
	  return p;
	}
      next ();
      Expr *e = new_expr (E_IDENT, l);
      e->name = n;
      /* Generic arguments: Foo[int]{}, foo[int](x).  */
      if (at (T_LBRACKET) && !cur ().nl_before && looks_like_generic_args ())
	{
	  next ();
	  while (!at (T_RBRACKET) && !at (T_EOF))
	    {
	      e->targs.push_back (parse_type_arg ());
	      if (!accept (T_COMMA))
		break;
	    }
	  expect (T_RBRACKET);
	}
      /* Struct init: Name{...} for type-like names, and, as with the
	 official compiler, &int{x} of a scalar type, a heap copy of x.  */
      bool scalar_box = pos_ >= 2 && toks_[pos_ - 2].kind == T_AMP
			&& is_builtin_type_name (n) && n != "string"
			&& n != "array" && n != "map" && n != "thread"
			&& n != "voidptr" && n != "byteptr" && n != "charptr"
			&& n != "IError" && n != "Error";
      /* The brace after a type name may be on the next line, as with the
	 official compiler.  */
      if (at (T_LBRACE)
	  && (!cur ().nl_before
	      || (no_struct_init_ == 0 && is_upper_name (n)))
	  && (is_upper_name (n) || n == "string" || n == "array"
	      || scalar_box)
	  && looks_like_struct_init ())
	{
	  TypeRef *t = new_typeref (TR_NAME, l);
	  t->name = n;
	  t->args = e->targs;
	  return parse_struct_init (t, l);
	}
      return e;
    }

  /* A closing brace is left for the block that it may close, unless it
     was reported already: a caller that waits for something else would
     report it forever.  */
  bool again = last_unexpected_ == pos_;
  if (!again)
    error_at (l, "unexpected %qs in expression", tok_kind_name (kind ()));
  errors_++;
  last_unexpected_ = pos_;
  if (at (T_EOF))
    {
      if (again)
	fatal_error (l, "unexpected end of file");
    }
  else if (!at (T_RBRACE) || again)
    next ();
  return new_expr (E_INT, l);
}

FileUnit *
Parser::parse_file_unit ()
{
  fu_ = new FileUnit ();
  fu_->path = path_;
  parse_top_level (fu_->decls, false);
  if (fu_->module_name.empty ())
    fu_->module_name = "main";
  for (auto *d : fu_->decls)
    d->file = fu_;
  if (find_attr (fu_->module_attrs, "translated"))
    fu_->is_translated = true;
  return fu_;
}

Expr *
Parser::parse_expr_only ()
{
  fu_ = nullptr;
  return parse_expr ();
}

} // anonymous namespace

FileUnit *
parse_file (const char *path, std::vector<Token> &toks,
	    const std::set<std::string> &siblings,
	    const std::set<std::string> &imported, static_cond_fn eval_cond)
{
  /* Collect the declared type names that start with a lower case letter
     or `_` (only valid in @[generated] modules), with those of the module's
     other files, and those that the file names with their module.  */
  std::set<std::string> lower = siblings;
  for (size_t i = 0; !imported.empty () && i + 2 < toks.size (); i++)
    if (toks[i].kind == T_NAME && toks[i + 1].kind == T_DOT
	&& toks[i + 2].kind == T_NAME && imported.count (toks[i + 2].val))
      lower.insert (toks[i + 2].val);
  for (size_t i = 0; i + 1 < toks.size (); i++)
    {
      TokKind k = toks[i].kind;
      if ((k == K_STRUCT || k == K_UNION || k == K_ENUM || k == K_INTERFACE
	   || k == K_TYPE) && toks[i + 1].kind == T_NAME
	  && !toks[i + 1].val.empty ()
	  && !(toks[i + 1].val[0] >= 'A' && toks[i + 1].val[0] <= 'Z'))
	lower.insert (toks[i + 1].val);
    }
  lower_type_names = &lower;
  Parser p (path, toks, eval_cond);
  FileUnit *fu = p.parse_file_unit ();
  lower_type_names = nullptr;
  return fu;
}

Expr *
parse_expr_string (const std::string &text, location_t loc)
{
  std::vector<Token> toks;
  Token t;
  /* Re-lex the text as if it were at LOC.  We cannot register a new line
     map here, so lex manually with a dummy file.  */
  (void) t;
  (void) loc;
  if (!lex_file ("<format>", text.c_str (), text.size (), toks))
    return nullptr;
  Parser p ("<format>", toks, nullptr);
  return p.parse_expr_only ();
}

} // namespace vfe
