/* v-ctrl.cc -- Lowering of V control flow expressions, literals,
   string conversion and closures.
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
#include "stringpool.h"
#include "stor-layout.h"
#include "fold-const.h"
#include "tree-iterator.h"
#include "gimple-expr.h"
#include "function.h"
#include "builtins.h"
#include "varasm.h"
#include "diagnostics/buffering.h"
#include "v-lower.h"

namespace vfe {

static tree
find_field (tree type, const char *name)
{
  for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
    if (DECL_NAME (f) && strcmp (IDENTIFIER_POINTER (DECL_NAME (f)), name) == 0)
      return f;
  return NULL_TREE;
}

static tree
component (tree obj, const char *name)
{
  tree f = find_field (TREE_TYPE (obj), name);
  gcc_assert (f);
  return build3 (COMPONENT_REF, TREE_TYPE (f), obj, f, NULL_TREE);
}

/* ---------------------------------------------------------------------
   Smart casts.  */

static bool
type_pattern (FnCtx &fc, Expr *p, VType *subject, VType **t, int *variant)
{
  *variant = -1;
  VType *us = unalias (subject);
  /* Named variants: Expr.Count or Count.  */
  if (us->kind == TK_SUM && !sum_variant_names (us).empty ())
    {
      std::string vn;
      /* Expr.Count, mod.Shape.Square, Opt[int].Some.  */
      if (p->kind == E_SELECTOR && p->a)
	vn = p->name;
      else if (p->kind == E_IDENT)
	vn = p->name;
      else if (p->kind == E_TYPE && p->type && p->type->kind == TR_NAME)
	vn = p->type->name;
      for (size_t i = 0; i < sum_variant_names (us).size (); i++)
	if (!vn.empty () && sum_variant_names (us)[i] == vn)
	  {
	    *variant = (int) i;
	    *t = sum_variants (us)[i];
	    return true;
	  }
    }
  VType *pt = nullptr;
  if (p->kind == E_NONE)
    {
      *t = bt.none;
      return true;
    }
  if (!is_type_expr (fc, p, &pt) || !pt)
    return false;
  *t = pt;
  if (us->kind == TK_SUM)
    *variant = sum_variant_index (us, pt);
  return true;
}

void
push_cast (FnCtx &fc, Expr *subject_expr, VType *from, VType *to,
	   int variant)
{
  std::string path;
  if (!expr_path (subject_expr, path))
    return;
  SmartCast c;
  c.path = path;
  c.from = from;
  c.to = to;
  c.variant = variant;
  /* As with the official compiler, only `x is T` of a variable needs it, and
     only for a block of its own: not in an assertion, say.  */
  c.says_mut = strip_parens (subject_expr)->is_mut || subject_expr->is_mut;
  c.is_mut = c.says_mut || fc.match_casts || fc.fallthrough_casts
	     || strip_parens (subject_expr)->kind != E_IDENT;
  c.in_else_chain = fc.else_chain_casts;
  c.fallthrough = fc.fallthrough_casts;
  c.of_match = fc.match_casts;
  if (fc.scopes.empty ())
    fc.push_scope ();
  fc.scopes.back ().casts.push_back (c);
}

/* The place X, or with SELF what it holds itself, is replaced: drop the
   smart casts, and the narrowings of options, of what is in it, for the rest
   of the current scope, as for an assignment, whose effect ends with the
   branch that it is in.  */

void
end_casts_here (FnCtx &fc, Expr *x, bool self)
{
  while (x && (x->kind == E_PAREN
	       || (x->kind == E_PREFIX && x->op == T_AMP)))
    x = x->a;
  std::string path;
  if (!x || !expr_path (x, path))
    return;
  end_casts_path (fc, path, self);
}

void
end_casts_path (FnCtx &fc, const std::string &path, bool self)
{
  if (fc.scopes.empty ())
    return;
  size_t cur = fc.scopes.size () - 1;
  for (size_t si = 0; si < fc.scopes.size (); si++)
    {
      Scope &sc = fc.scopes[si];
      for (auto it = sc.casts.begin (); it != sc.casts.end ();)
	{
	  const std::string &p = it->path;
	  bool inside = p.size () > path.size ()
			&& p.compare (0, path.size (), path) == 0
			&& (p[path.size ()] == '.' || p[path.size ()] == '[');
	  if (inside || (self && p == path))
	    {
	      if (si != cur)
		fc.scopes[cur].ended_casts.push_back (std::make_pair (si, *it));
	      it = sc.casts.erase (it);
	    }
	  else
	    ++it;
	}
    }
}

/* A call that is given the place X as a `mut` argument or receiver may
   replace what is in it, or with SELF what it holds itself: the variant or
   the value that the smart casts, and the narrowings of options, of these
   rely on may be gone.  As with the official compiler, such a call ends the
   casts after the statement that it is in, if that is one of the block that
   the cast is made for, or of a loop in it; not those of the blocks around,
   nor those of the branches of a match.  Where they go on, each read through
   them checks what the place holds, but with -fv-issue-compatible.  */

void
invalidate_casts (FnCtx &fc, Expr *x, bool self)
{
  while (x && (x->kind == E_PAREN
	       || (x->kind == E_PREFIX && x->op == T_AMP)))
    x = x->a;
  std::string path;
  if (x && expr_path (x, path))
    fc.cast_ends.push_back (std::make_pair (path, self));
}

/* Whether X is narrowed, of a type other than T to T itself: what takes a
   T, `mut`, then replaces what the sum, the interface or the option that X
   is holds, by a value of the same variant.  */

bool
narrowed_from_other (FnCtx &fc, Expr *x, VType *t)
{
  x = strip_parens (x);
  std::string path;
  if (!x || !expr_path (x, path))
    return false;
  const SmartCast *first = nullptr, *last = nullptr;
  for (auto &sc : fc.scopes)
    for (auto &c : sc.casts)
      if (c.path == path)
	{
	  if (!first)
	    first = &c;
	  last = &c;
	}
  return last && unalias (first->from) != unalias (t)
	 && unalias (last->to) == unalias (t);
}

/* Whether the place PATH is HOLDER or in it.  */

static bool
path_in (const std::string &path, const std::string &holder)
{
  return path == holder
	 || (path.size () > holder.size ()
	     && path.compare (0, holder.size (), holder) == 0
	     && (path[holder.size ()] == '.' || path[holder.size ()] == '['));
}

/* Whether evaluating E may replace the value at PATH: E passes it, or
   what holds it, as a `mut` argument, or calls a `mut` method on it, as
   the official compiler checks in the right operand of ||.  */

static bool
cond_may_replace (FnCtx &fc, Expr *e, const std::string &path)
{
  if (!e || e->kind == E_FN_LIT || e->kind == E_LAMBDA)
    return false;
  if (e->kind == E_CALL)
    {
      for (Expr *a : e->args)
	{
	  std::string ap;
	  if (a && a->is_mut && expr_path (a, ap) && path_in (path, ap))
	    return true;
	}
      std::string rp;
      if (e->a && e->a->kind == E_SELECTOR && expr_path (e->a->a, rp)
	  && path_in (path, rp))
	{
	  VType *rt = expr_static_type (fc, e->a->a);
	  while (rt && unalias (rt)->kind == TK_PTR)
	    rt = unalias (rt)->elem;
	  FnInfo *m = rt ? find_method (rt, e->a->name, nullptr) : nullptr;
	  if (m && m->recv_mut)
	    return true;
	}
    }
  if (cond_may_replace (fc, e->a, path) || cond_may_replace (fc, e->b, path)
      || cond_may_replace (fc, e->c, path))
    return true;
  for (Expr *a : e->args)
    if (cond_may_replace (fc, a, path))
      return true;
  return false;
}

/* Whether the block B ends by leaving the function: with a return, a call
   of a function that does not return, or an if whose branches all do; not
   with break or continue.  The official compiler also takes `assert false`
   for one.  */

/* Whether the match X always takes one of its branches: it has an else, or
   its subject is a sum, an enum or a bool, of which it has to cover all
   values.  Where the subject is a variable of a block that is not lowered
   yet, its patterns tell.  */

static bool
match_covers_all (FnCtx &fc, Expr *x)
{
  if (x->matches.back ().is_else)
    return true;
  VType *t = expr_type_quiet (fc, x->a);
  t = t && !is_error (t) ? unalias (t) : nullptr;
  while (t && t->kind == TK_PTR && t->elem)
    t = unalias (t->elem);
  if (t)
    return t->kind == TK_SUM || t->kind == TK_ENUM || t->kind == TK_BOOL;
  for (auto &br : x->matches)
    for (Expr *p : br.patterns)
      {
	/* A type, or a value of an enum or a named variant.  */
	p = strip_parens (p);
	VType *pt = nullptr;
	if (p->kind != E_ENUM_VAL && p->kind != E_BOOL
	    && !is_type_expr (fc, p, &pt)
	    && !(p->kind == E_SELECTOR && p->a
		 && is_type_expr (fc, p->a, &pt)))
	  return false;
      }
  return true;
}

/* Whether the block B has a statement of the kind KIND, but for those of the
   function literals in it.  */

static bool
block_has (Block *b, StmtKind kind)
{
  std::function<bool (Expr *)> ex;
  std::function<bool (Stmt *)> st = [&] (Stmt *s) -> bool {
    if (!s)
      return false;
    if (s->kind == kind || block_has (s->body, kind) || ex (s->expr)
	|| ex (s->msg) || st (s->init) || st (s->post) || st (s->else_stmt))
      return true;
    for (Expr *x : s->lhs)
      if (ex (x))
	return true;
    for (Expr *x : s->rhs)
      if (ex (x))
	return true;
    return false;
  };
  ex = [&] (Expr *e) -> bool {
    if (!e || e->kind == E_FN_LIT || e->kind == E_LAMBDA)
      return false;
    if (ex (e->a) || ex (e->b) || ex (e->c) || block_has (e->block, kind))
      return true;
    for (Expr *a : e->args)
      if (ex (a))
	return true;
    for (auto &br : e->ifs)
      if (ex (br.cond) || block_has (br.body, kind))
	return true;
    for (auto &br : e->matches)
      if (block_has (br.body, kind))
	return true;
    for (auto &br : e->selects)
      if (st (br.stmt) || block_has (br.body, kind))
	return true;
    return false;
  };
  if (b)
    for (Stmt *s : b->stmts)
      if (st (s))
	return true;
  return false;
}

/* Whether the call X is of a function that does not return.  */

static bool
call_never_returns (FnCtx &fc, Expr *x)
{
  Expr *c = x->a ? strip_parens (x->a) : nullptr;
  if (!c)
    return false;
  auto marked = [] (FnInfo *f) {
    FnDecl *d = !f ? nullptr : f->decl ? f->decl
		: f->generic_of ? f->generic_of->decl : nullptr;
    return d && find_attr (d->attrs, "noreturn");
  };
  if (c->kind == E_IDENT)
    {
      if (fc.lookup_var (c->name))
	return false;
      return c->name == "panic" || c->name == "exit"
	     || marked (find_fn_named (fc, c->name));
    }
  if (c->kind != E_SELECTOR || !c->a)
    return false;
  Expr *q = strip_parens (c->a);
  if (q->kind == E_IDENT && !fc.lookup_var (q->name))
    {
      if (q->name == "C")
	return c->name == "exit" || c->name == "abort"
	       || marked (find_c_fn (fc.mod, c->name));
      if (fc.file)
	{
	  FileScope &fs = file_scope (fc.file);
	  auto it = fs.aliases.find (q->name);
	  if (it != fs.aliases.end ())
	    {
	      auto f = it->second->fns.find (c->name);
	      return f != it->second->fns.end () && marked (f->second);
	    }
	}
    }
  VType *t = expr_type_quiet (fc, q);
  while (t && !is_error (t) && unalias (t)->kind == TK_PTR
	 && unalias (t)->elem)
    t = unalias (t)->elem;
  return t && !is_error (t) && marked (find_method (t, c->name, nullptr));
}

static bool leaves_function (FnCtx &fc, Block *b);

/* Whether nothing is executed after the statement S in its function.  */

static bool
stmt_leaves (FnCtx &fc, Stmt *s)
{
  if (s->kind == S_RETURN)
    return true;
  if (s->kind == S_BLOCK || s->kind == S_LOCK)
    return leaves_function (fc, s->body);
  if (s->kind == S_FOR)
    return !block_has (s->body, S_BREAK);
  if (s->kind == S_ASSERT)
    return flag_v_issue_compatible && s->expr && s->expr->kind == E_BOOL
	   && !s->expr->flag;
  if (s->kind == S_COMPTIME_IF)
    {
      /* All of its branches, or in an instance of a generic function, the
	 one that it takes.  */
      bool all = true;
      for (Stmt *c = s; c; c = c->else_stmt)
	{
	  all = all && leaves_function (fc, c->body);
	  if (c->kind == S_COMPTIME_IF && !c->else_stmt)
	    all = false;
	  if (c->kind != S_COMPTIME_IF)
	    break;
	}
      if (all)
	return true;
      if (fc.subst.empty ())
	return s->expr && s->expr->kind == E_BOOL && s->expr->flag
	       && leaves_function (fc, s->body);
      for (Stmt *c = s; c; c = c->else_stmt)
	if (c->kind != S_COMPTIME_IF || eval_comptime_cond (fc, c->expr))
	  return leaves_function (fc, c->body);
      return false;
    }
  if (s->kind != S_EXPR || !s->expr)
    return false;
  Expr *x = strip_parens (s->expr);
  if (x->kind == E_UNSAFE || x->kind == E_LOCK)
    return leaves_function (fc, x->block);
  if (x->kind == E_IF && !x->ifs.empty () && !x->ifs.back ().cond)
    {
      for (auto &br : x->ifs)
	if (!leaves_function (fc, br.body))
	  return false;
      return true;
    }
  if (x->kind == E_MATCH && !x->matches.empty ())
    {
      bool all = match_covers_all (fc, x);
      for (auto &br : x->matches)
	all = all && leaves_function (fc, br.body);
      return all;
    }
  if (x->kind == E_COMPTIME_CALL)
    return x->name == "compile_error";
  return x->kind == E_CALL && call_never_returns (fc, x);
}

static bool
leaves_function (FnCtx &fc, Block *b)
{
  if (b)
    for (Stmt *s : b->stmts)
      if (stmt_leaves (fc, s))
	return true;
  return false;
}

/* Report the function or the function literal D, which returns a RET, where
   its end is reached without a return statement.  The official compiler does
   too, but for where a statement of it has an `or' block that leaves the
   function, which it does only sometimes.  */

void
check_missing_return (FnCtx &fc, FnDecl *d, VType *ret, bool literal)
{
  VType *u = ret ? unalias (ret) : nullptr;
  if (!u || is_error (u) || u->kind == TK_VOID || translated_code (fc)
      || ((u->kind == TK_OPTION || u->kind == TK_RESULT)
	  && (!u->elem || unalias (u->elem)->kind == TK_VOID))
      || find_attr (d->attrs, "naked") || find_attr (d->attrs, "_naked")
      || leaves_function (fc, d->body))
    return;
  Upstream up = Upstream::error;
  /* Nor does it look into what ends a generic function by propagating the
     failure of a call.  */
  Stmt *last = d->body->stmts.empty () ? nullptr : d->body->stmts.back ();
  if (!fc.subst.empty () && last && last->kind == S_EXPR && last->expr)
    {
      Expr *x = strip_parens (last->expr);
      if (x->kind == E_OR && (x->or_kind == OR_PROPAGATE_OPT
			      || x->or_kind == OR_PROPAGATE_RES))
	up = Upstream::none;
    }
  for (Stmt *s : d->body->stmts)
    {
      std::vector<Expr *> xs (s->rhs);
      xs.push_back (s->expr);
      for (Expr *x : xs)
	if (x && strip_parens (x)->kind == E_OR
	    && leaves_function (fc, strip_parens (x)->block))
	  up = Upstream::none;
    }
  if (literal)
    stricter_rule (d->loc, up, "missing return at the end of an anonymous "
		   "function");
  else
    stricter_rule (d->loc, up, "missing return at end of function %qs",
		   d->name.c_str ());
}

/* Whether the block B has nothing but asm blocks.  Sets *SOME if it has
   one.  */

bool
only_asm_p (FnCtx &fc, Block *b, bool *some)
{
  if (b)
    for (Stmt *s : b->stmts)
      {
	if (s->kind == S_ASM && some)
	  *some = true;
	if (s->kind == S_ASM
	    || (s->kind == S_BLOCK && only_asm_p (fc, s->body, some)))
	  continue;
	if (s->kind == S_COMPTIME_IF)
	  {
	    Stmt *c = s;
	    while (c && c->kind == S_COMPTIME_IF
		   && !eval_comptime_cond (fc, c->expr))
	      c = c->else_stmt;
	    if (!c || only_asm_p (fc, c->body, some))
	      continue;
	    return false;
	  }
	Expr *x = s->kind == S_EXPR ? strip_parens (s->expr) : nullptr;
	if (!x || x->kind != E_UNSAFE || !only_asm_p (fc, x->block, some))
	  return false;
      }
  return true;
}

/* As the official compiler, refuse the function D, which @[noreturn] marks,
   where it may return after all.  */

void
check_noreturn_body (FnCtx &fc, FnDecl *d)
{
  bool returns = block_has (d->body, S_RETURN);
  if (!returns && leaves_function (fc, d->body))
    return;
  /* GCC need not warn about it too.  */
  TREE_THIS_VOLATILE (fc.fndecl) = 0;
  if (returns)
    error_at (d->loc, "%<@[noreturn]%> functions cannot use return "
	      "statements");
  else
    error_at (d->loc, "%<@[noreturn]%> functions should end with a call to "
	      "another %<@[noreturn]%> function, or with an infinite "
	      "%<for {}%> loop");
}

/* Whether a statement of the block B may replace what PATH is, or what it
   is a part of.  */

static bool
block_may_replace (FnCtx &fc, Block *b, const std::string &path)
{
  if (!b)
    return false;
  std::function<bool (Expr *)> ex;
  std::function<bool (Stmt *)> st = [&] (Stmt *s) -> bool {
    if (!s)
      return false;
    if (s->kind == S_ASSIGN)
      for (Expr *l : s->lhs)
	{
	  std::string lp;
	  if (expr_path (strip_parens (l), lp) && path_in (path, lp))
	    return true;
	}
    for (Expr *x : s->lhs)
      if (ex (x))
	return true;
    for (Expr *x : s->rhs)
      if (ex (x))
	return true;
    return ex (s->expr) || ex (s->msg) || st (s->init) || st (s->post)
	   || st (s->else_stmt) || block_may_replace (fc, s->body, path);
  };
  ex = [&] (Expr *e) -> bool {
    if (!e || e->kind == E_FN_LIT || e->kind == E_LAMBDA)
      return false;
    if (cond_may_replace (fc, e, path) || ex (e->a) || ex (e->b) || ex (e->c)
	|| block_may_replace (fc, e->block, path))
      return true;
    for (Expr *a : e->args)
      if (ex (a))
	return true;
    for (auto &br : e->ifs)
      if (ex (br.cond) || block_may_replace (fc, br.body, path))
	return true;
    for (auto &br : e->matches)
      if (block_may_replace (fc, br.body, path))
	return true;
    for (auto &br : e->selects)
      if (st (br.stmt) || block_may_replace (fc, br.body, path))
	return true;
    return false;
  };
  for (Stmt *s : b->stmts)
    if (st (s))
      return true;
  return false;
}

/* Whether a weak cast (see SmartCast) narrows E, whose path is then PATH.  */

bool
v_weak_cast (FnCtx &fc, Expr *e, std::string *path)
{
  Expr *x = e ? strip_parens (e) : nullptr;
  if (!x || !expr_path (x, *path) || *path == fc.uncast_path)
    return false;
  const SmartCast *c = fc.find_cast (*path);
  return c && (c->weak || c->weakened);
}

/* Make the casts of sums of the current scope from number FROM on weak, and
   drop the others if ONLY_SUMS.  */

static void
weaken_casts (FnCtx &fc, size_t from, bool only_sums)
{
  auto &casts = fc.scopes.back ().casts;
  for (size_t i = casts.size (); i-- > from;)
    if (casts[i].from && unalias (casts[i].from)->kind == TK_SUM)
      casts[i].weak = true;
    else if (only_sums)
      casts.erase (casts.begin () + i);
}

/* Whether E reads what may change: a mutable variable, a global variable or
   what a reference refers to.  */

static bool
reads_changing (FnCtx &fc, Expr *e)
{
  if (!e)
    return false;
  if (e->kind == E_IDENT)
    {
      if (LocalVar *lv = fc.lookup_var (e->name))
	return lv->is_mut || lv->is_shared;
      return fc.mod && find_global (fc.mod, e->name);
    }
  if (e->kind == E_PREFIX && e->op == T_STAR)
    return true;
  if ((e->kind == E_SELECTOR || e->kind == E_INDEX) && e->a)
    {
      const Expr *root = e->a;
      while (root && (root->kind == E_SELECTOR || root->kind == E_INDEX
		      || root->kind == E_PAREN))
	root = root->a;
      /* Not the name of a module.  */
      VType *t = root && root->kind == E_IDENT && fc.lookup_var (root->name)
		 ? expr_type_quiet (fc, e->a) : nullptr;
      if (t && unalias (t)->kind == TK_PTR)
	return true;
    }
  if (reads_changing (fc, e->a) || reads_changing (fc, e->b)
      || reads_changing (fc, e->c))
    return true;
  for (Expr *x : e->args)
    if (reads_changing (fc, x))
      return true;
  return false;
}

/* The smart casts of the condition COND where it holds (WHEN) or where it
   does not, as with the official compiler: where it holds, `x is T`,
   `x != none` and both operands of &&; where it does not, `x !is T`,
   `x == none` and, with DISJUNCTIONS, both operands of ||, except for
   what the right one may replace.  No other negation narrows.  */

static void
add_cond_casts (FnCtx &fc, Expr *cond, bool when, bool disjunctions)
{
  if (!cond)
    return;
  /* Also through _likely_ and _unlikely_, as with the official
     compiler.  */
  while (cond->kind == E_PAREN || cond->kind == E_LIKELY)
    cond = cond->a;
  /* An immutable bool made by a condition stands for it, as with the
     official compiler, where nothing that the condition reads may change:
     sums that it tests are narrowed.  */
  if (cond->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (cond->name);
      if (!lv || lv->is_mut || lv->is_param || lv->captured || !lv->init_expr
	  || !lv->type || unalias (lv->type)->kind != TK_BOOL
	  || reads_changing (fc, lv->init_expr))
	return;
      if (fc.scopes.empty ())
	fc.push_scope ();
      size_t before = fc.scopes.back ().casts.size ();
      add_cond_casts (fc, lv->init_expr, when, true);
      weaken_casts (fc, before, true);
      return;
    }
  if (cond->kind == E_INFIX && cond->op == T_AND && when)
    {
      add_cond_casts (fc, cond->a, true, disjunctions);
      add_cond_casts (fc, cond->b, true, disjunctions);
      return;
    }
  if (cond->kind == E_INFIX && cond->op == T_OR && !when && disjunctions)
    {
      if (fc.scopes.empty ())
	fc.push_scope ();
      size_t before = fc.scopes.back ().casts.size ();
      add_cond_casts (fc, cond->a, false, true);
      auto &casts = fc.scopes.back ().casts;
      for (size_t i = before; i < casts.size ();)
	if (cond_may_replace (fc, cond->b, casts[i].path))
	  casts.erase (casts.begin () + i);
	else
	  i++;
      add_cond_casts (fc, cond->b, false, true);
      weaken_casts (fc, before, false);
      return;
    }
  if (cond->kind == E_IS && cond->flag != when)
    {
      /* What a weak cast narrows is tested as a whole, for a cast that is not
	 weak.  */
      WholeValue whole (fc, cond->a);
      VType *st = expr_static_type (fc, cond->a);
      if (!st)
	return;
      VType *us = unalias (st);
      VType *from = st;
      while (us->kind == TK_PTR)
	{
	  from = us->elem;
	  us = unalias (us->elem);
	}
      if (us->kind != TK_SUM && us->kind != TK_IFACE)
	return;
      VType *to = nullptr;
      int variant = -1;
      /* As with the official compiler, `is` of a named variant, whose
	 payload a match binds to a name, leaves the value as it is.  */
      if (us->kind == TK_SUM && !sum_variant_names (us).empty ())
	return;
      if (!cond->name.empty () && us->kind == TK_SUM)
	{
	  for (size_t i = 0; i < sum_variant_names (us).size (); i++)
	    if (sum_variant_names (us)[i] == cond->name)
	      {
		variant = (int) i;
		to = sum_variants (us)[i];
	      }
	}
      else
	{
	  if (us->kind == TK_SUM && cond->type && cond->type->kind == TR_NAME
	      && (cond->type->mod.empty ()
		  || lookup_type_name ("", cond->type->mod, fc.tctx (),
				       cond->loc, true) == us))
	    for (size_t i = 0; i < sum_variant_names (us).size (); i++)
	      if (sum_variant_names (us)[i] == cond->type->name)
		{
		  variant = (int) i;
		  to = sum_variants (us)[i];
		}
	  if (!to)
	    {
	      to = fc.resolve (cond->type);
	      if (is_error (to))
		return;
	      if (us->kind == TK_SUM)
		variant = sum_variant_index (us, to);
	      /* `r is &V` for a reference R to a sum with the variant V.  */
	      if (us->kind == TK_SUM && variant < 0
		  && unalias (st)->kind == TK_PTR
		  && unalias (to)->kind == TK_PTR)
		{
		  variant = sum_variant_index (us, unalias (to)->elem);
		  if (variant >= 0)
		    to = unalias (to)->elem;
		}
	    }
	}
      if (to && unalias (to)->kind == TK_VOID)
	return;
      VariantPath np;
      if (us->kind == TK_SUM && variant < 0 && to
	  && nested_variant_path (us, to, np))
	{
	  /* A variant of a variant that is a sum itself: narrow through
	     it.  */
	  for (size_t k = 0; k < np.size (); k++)
	    push_cast (fc, cond->a, np[k].first,
		       k + 1 < np.size () ? np[k + 1].first : to,
		       np[k].second);
	  return;
	}
      push_cast (fc, cond->a, from, to, variant);
      return;
    }
  /* x != none (when true) or x == none (when false), or none on the
     left, or nil for an option of a reference.  */
  auto none_p = [] (Expr *x) { return x->kind == E_NONE || x->kind == E_NIL; };
  if (cond->kind == E_INFIX && (cond->op == T_NE || cond->op == T_EQ)
      && (none_p (cond->b) || none_p (cond->a))
      && ((cond->op == T_NE) == when))
    {
      Expr *x = none_p (cond->b) ? cond->a : cond->b;
      WholeValue whole (fc, x);
      VType *st = expr_static_type (fc, x);
      if (st && unalias (st)->kind == TK_OPTION)
	push_cast (fc, x, st, unalias (st)->elem, -1);
    }
}

void
add_cond_smartcasts (FnCtx &fc, Expr *cond, bool when)
{
  add_cond_casts (fc, cond, when, true);
}

bool
block_exits (Block *b)
{
  if (!b || b->stmts.empty ())
    return false;
  Stmt *s = b->stmts.back ();
  if (s->kind == S_RETURN || s->kind == S_BREAK || s->kind == S_CONTINUE
      || s->kind == S_GOTO)
    return true;
  if (s->kind == S_EXPR && s->expr->kind == E_CALL && s->expr->a
      && s->expr->a->kind == E_IDENT
      && (s->expr->a->name == "panic" || s->expr->a->name == "exit"))
    return true;
  return false;
}

/* ---------------------------------------------------------------------
   if.  */

struct IfResult
{
  tree var = NULL_TREE;
  VType *type = nullptr;
  bool any_value = false;
  /* The enum of the first branch whose value is one, which gives the
     shorthand values of the later branches their type, as with the
     official compiler.  */
  VType *enum_hint = nullptr;
  /* Whether a branch's value is a float literal, to which the integer
     literals of the others promote.  */
  bool float_arms = false;
  /* Whether a branch's value is `none`, which makes an option of the
     value of the others where nothing else gives the type.  */
  bool none_arm = false;
  /* Whether TYPE is of several values of which those in the places where
     a branch gives `none` were made options, of which the others may give
     the payloads.  */
  bool slots_wrap = false;
  /* Whether the float literals of the later branches are cut to the integer
     that the first branch gives, as the official compiler does in an if
     that is not returned.  */
  bool cut_floats = false;
  /* The branches whose value never completes, as a nested if or match
     whose branches all exit.  */
  std::set<Block *> noreturn_bodies;
  /* The branches that go on without giving a value.  */
  std::vector<Block *> void_bodies;
  /* Whether the widest number type that the branches give is that of them
     all, as in a match.  */
  bool promotes = false;
  /* Whether the first branch that gives a value gives an integer literal,
     and whether all so far give character literals that are bytes.  */
  bool first_lit = false, byte_runes = false;
  /* The assignments of the values.  */
  std::vector<tree> sets;
};

/* Make the value of RES one of type T, a number type, also in the branches
   that were lowered already.  */

static void
retype_branches (FnCtx &fc, IfResult &res, VType *t)
{
  res.type = t;
  res.var = fc.tmp_for (t);
  tree gt = TREE_TYPE (res.var);
  for (tree m : res.sets)
    {
      TREE_TYPE (m) = gt;
      TREE_OPERAND (m, 0) = res.var;
      TREE_OPERAND (m, 1) = fold_convert (gt, TREE_OPERAND (m, 1));
    }
}

/* How wide the number type T is among those of the branches of a match, as
   with the official compiler; 0 for other types.  */

static int
branch_number_rank (VType *t)
{
  VType *u = unalias (t);
  if (u->kind == TK_FLOAT)
    return u->bits > 32 ? 11 : 10;
  if (u->kind != TK_INT || u->is_char)
    return 0;
  return u == bt.int_ || u == bt.isize ? 3 : u->bits == 8 ? 1
	 : u->bits == 16 ? 2 : u->bits == 32 ? 4 : u->bits == 64 ? 5 : 6;
}

/* Give RES, of a match that nothing else gives a type, the type of the
   value V of a later branch if that is the wider one.  */

static void
promote_branches (FnCtx &fc, IfResult &res, const Value &v)
{
  VType *rt_ = unalias (res.type), *vt = unalias (v.type);
  int r = branch_number_rank (rt_), n = branch_number_rank (vt);
  if (vt->kind == TK_FLOAT_LIT && r && r != 11 && !rt_->is_rune
      && !res.first_lit)
    retype_branches (fc, res, bt.f64);
  else if (r && n && rt_ != vt && (r >= 10) == (n >= 10))
    {
      if (n > r)
	retype_branches (fc, res, vt);
      else if (res.type != rt_)
	res.type = rt_;
    }
}

/* Where the block B, at LOC, ends, for messages.  */

static location_t
block_end_loc (Block *b, location_t loc)
{
  if (!b || b->stmts.empty ())
    return b && b->loc != UNKNOWN_LOCATION ? b->loc : loc;
  Stmt *s = b->stmts.back ();
  return s->loc != UNKNOWN_LOCATION ? s->loc : loc;
}

/* Report a branch of E, an `if' or a `match' as WHAT says, that gives no
   value where RES has the values of others.  */

static bool
refuse_void_branches (const IfResult &res, Expr *e, const char *what)
{
  if (!res.var || res.void_bodies.empty ())
    return false;
  error_at (block_end_loc (res.void_bodies[0], e->loc), "%qs expression "
	    "requires an expression with a value as the last statement of "
	    "every branch", what);
  return true;
}

/* Report the block of the `or' E, which gives BV, where the value of type T
   that it is for is used and the code after it goes on without one.  ERRORS
   is the number of errors before the block.  */

void
check_or_value (FnCtx &fc, Expr *e, const Value &bv, VType *t, bool unused,
		int errors)
{
  if (unused || bv.noreturn || !bv.type || bv.type->kind != TK_VOID
      || errorcount != errors || block_exits (e->block)
      || leaves_function (fc, e->block))
    return;
  if (!e->block || e->block->stmts.empty ())
    error_at (e->loc, "expression requires a non empty %<or {}%> block");
  else
    error_at (block_end_loc (e->block, e->loc), "%<or%> block must provide a "
	      "value of type %qs, or leave it with %<return%>, %<continue%>, "
	      "%<break%> or a function that does not return, as %<panic()%> "
	      "or %<exit()%>", t->name.c_str ());
}

/* The option that an if or a match expression of the branches BODIES
   gives where EXPECTED does not say, as with the official compiler: a
   ?T, where a branch gives `none` and the others a T.  Null otherwise.  */

static VType *
none_branch_option (FnCtx &fc, const std::vector<Block *> &bodies,
		    VType *expected, IfResult &res)
{
  if (expected && unalias (expected)->kind != TK_VOID)
    return nullptr;
  bool &has_none = res.none_arm;
  auto value_of = [] (Block *b) -> Expr * {
    if (!b || b->stmts.empty () || b->stmts.back ()->kind != S_EXPR
	|| !b->stmts.back ()->expr)
      return nullptr;
    return strip_parens (b->stmts.back ()->expr);
  };
  /* Of branches that give several values, `none` among them: each place
     where a branch gives `none` is an option of what the others give
     there, as with the official compiler.  So is a place where one gives
     a float literal and another an integer literal an f64.  */
  auto number_lit = [] (Expr *a, ExprKind k) {
    a = strip_parens (a);
    if (a->kind == E_PREFIX && a->op == T_MINUS && a->a)
      a = strip_parens (a->a);
    return a->kind == k;
  };
  size_t n = 0;
  bool slot_none = false, same_len = true;
  std::vector<int> lits;
  for (Block *b : bodies)
    if (Expr *x = value_of (b))
      if (x->kind == E_TUPLE)
	{
	  if (n && n != x->args.size ())
	    same_len = false;
	  n = x->args.size ();
	  if (lits.size () < n)
	    lits.resize (n, 0);
	  for (size_t i = 0; i < x->args.size (); i++)
	    {
	      Expr *a = x->args[i];
	      if (strip_parens (a)->kind == E_NONE)
		slot_none = true;
	      lits[i] |= number_lit (a, E_FLOAT) ? 1
			 : number_lit (a, E_INT) ? 2 : 0;
	    }
	}
  bool slot_float = false;
  for (int l : lits)
    if (l == 3)
      slot_float = true;
  if ((slot_none || slot_float) && same_len && n)
    {
      std::vector<VType *> slots (n, nullptr), call_slots;
      std::vector<bool> opt (n, false);
      for (Block *b : bodies)
	{
	  Expr *x = value_of (b);
	  if (!x)
	    continue;
	  /* A call that returns several values gives their types, where
	     `none` is only for the options among them.  */
	  if (x->kind != E_TUPLE)
	    {
	      VType *t = expr_type_quiet (fc, x);
	      VType *u = t ? unalias (t) : nullptr;
	      if (!u || u->kind != TK_TUPLE || u->elems.size () != n)
		return nullptr;
	      if (call_slots.empty ())
		call_slots = u->elems;
	      continue;
	    }
	  for (size_t i = 0; i < n; i++)
	    {
	      Expr *a = strip_parens (x->args[i]);
	      if (a->kind == E_NONE)
		opt[i] = true;
	      else if (!slots[i] && a->kind != E_FN_LIT)
		{
		  VType *t = expr_type_quiet (fc, a);
		  if (t && !is_error (t))
		    slots[i] = t;
		}
	    }
	}
      if (!call_slots.empty ())
	{
	  for (size_t i = 0; i < n; i++)
	    if (opt[i] && unalias (call_slots[i])->kind != TK_OPTION)
	      return nullptr;
	  return tuple_of (call_slots);
	}
      res.slots_wrap = true;
      for (size_t i = 0; i < n; i++)
	{
	  if (!slots[i])
	    return nullptr;
	  VType *u = unalias (slots[i]);
	  if (u->kind == TK_VOID || u->kind == TK_NONE)
	    return nullptr;
	  if (u->kind == TK_FLOAT_LIT
	      || (u->kind == TK_INT_LIT && lits[i] == 3))
	    slots[i] = bt.f64;
	  else if (u->kind == TK_INT_LIT)
	    slots[i] = bt.int_;
	  if (opt[i] && u->kind != TK_OPTION && u->kind != TK_RESULT)
	    slots[i] = option_of (slots[i]);
	}
      return tuple_of (slots);
    }
  for (Block *b : bodies)
    if (Expr *x = value_of (b))
      if (x->kind == E_NONE)
	has_none = true;
  if (!has_none)
    return nullptr;
  /* The type of the first other value that has one by itself; not of an
     anonymous function, whose body would be lowered.  */
  VType *t = nullptr;
  for (Block *b : bodies)
    if (Expr *x = value_of (b))
      if (x->kind != E_NONE && x->kind != E_FN_LIT && !t)
	t = expr_type_quiet (fc, x);
  if (!t || is_error (t))
    return nullptr;
  VType *u = unalias (t);
  if (u->kind == TK_VOID || u->kind == TK_NONE || u->kind == TK_OPTION
      || u->kind == TK_RESULT)
    return nullptr;
  if (u->kind == TK_INT_LIT)
    t = bt.int_;
  else if (u->kind == TK_FLOAT_LIT)
    t = bt.f64;
  return option_of (t);
}

/* The sum type or the interface that the if expression E gives where
   EXPECTED does not say, as with the official compiler: that which a
   branch gives where the others give its variants or types that
   implement it.  Null otherwise.  A match takes the type of its first
   branch, as with the official compiler.  */

static VType *
sum_branch_type (FnCtx &fc, Expr *e, VType *expected)
{
  if (expected && unalias (expected)->kind != TK_VOID)
    return nullptr;
  std::vector<VType *> types;
  VType *sum = nullptr;
  for (size_t i = 0; i < e->ifs.size (); i++)
    {
      Block *b = e->ifs[i].body;
      if (!b || b->stmts.empty () || b->stmts.back ()->kind != S_EXPR
	  || !b->stmts.back ()->expr)
	continue;
      Expr *x = strip_parens (b->stmts.back ()->expr);
      if (x->kind == E_FN_LIT || x->kind == E_NONE)
	return nullptr;
      /* Typed with what the conditions narrow there, as the branch is
	 lowered.  */
      fc.push_scope ();
      bool saved_else = fc.else_chain_casts;
      fc.else_chain_casts = true;
      for (size_t j = 0; j < i; j++)
	if (e->ifs[j].cond && !e->ifs[j].is_guard)
	  add_cond_smartcasts (fc, e->ifs[j].cond, false);
      fc.else_chain_casts = saved_else;
      if (e->ifs[i].cond && !e->ifs[i].is_guard)
	add_cond_smartcasts (fc, e->ifs[i].cond, true);
      VType *t = expr_type_quiet (fc, x);
      fc.pop_scope ();
      if (t && is_error (t))
	t = nullptr;
      types.push_back (t);
      if (t && (unalias (t)->kind == TK_SUM || unalias (t)->kind == TK_IFACE)
	  && !sum)
	sum = t;
    }
  /* In a translated file, branches of scalars of other types give the
     type of C's usual arithmetic conversions of them.  */
  if (!sum && types.size () >= 2 && translated_code (fc))
    {
      VType *common = nullptr;
      bool differ = false;
      for (VType *t : types)
	{
	  if (!t || !c_scalar (t))
	    return nullptr;
	  if (!common)
	    common = t;
	  else if (unalias (t) != unalias (common))
	    {
	      differ = true;
	      common = c_common (common, t);
	    }
	}
      return differ ? common : nullptr;
    }
  if (!sum || types.size () < 2)
    return nullptr;
  /* The others may also be of no type here, as a narrowed value that a
     branch's condition gives.  */
  for (VType *t : types)
    {
      if (!t || unalias (t) == unalias (sum))
	continue;
      VType *d = unalias (t)->kind == TK_INT_LIT ? bt.int_
		 : unalias (t)->kind == TK_FLOAT_LIT ? bt.f64 : t;
      if (unalias (sum)->kind == TK_SUM
	  ? sum_variant_index (unalias (sum), d) < 0
	  : !type_implements (d, unalias (sum)))
	return nullptr;
    }
  return sum;
}

/* The type of the match expression E where nothing else gives it, as
   with the official compiler: when its first branch gives an integer
   literal, that of the first later branch that gives something else, if
   that is a builtin integer of 32 bits or more.  As with the official
   compiler too, a later branch that converts to a number other than an
   int or an i32 is then refused.  Null otherwise.  */

static VType *
literal_first_match_type (FnCtx &fc, Expr *e)
{
  std::vector<Expr *> tails;
  for (auto &br : e->matches)
    {
      Block *b = br.body;
      if (b && !b->stmts.empty () && b->stmts.back ()->kind == S_EXPR
	  && b->stmts.back ()->expr)
	tails.push_back (strip_parens (b->stmts.back ()->expr));
    }
  if (tails.size () < 2)
    return nullptr;
  /* As with the official compiler, a number that the first branch converts
     to a type takes no other type that another one converts to, and no
     literal that does not fit.  */
  VType *first = nullptr;
  if (tails[0]->kind == E_CALL && tails[0]->a && fc.subst.empty ()
      && (tails[0]->a->kind == E_TYPE || is_type_expr (fc, tails[0]->a, &first)))
    {
      first = expr_type_quiet (fc, tails[0]);
      VType *fu = first ? unalias (first) : nullptr;
      if (!fu || (fu->kind != TK_INT && fu->kind != TK_FLOAT) || fu->is_char)
	return nullptr;
      for (size_t i = 1; i < tails.size (); i++)
	{
	  Expr *x = tails[i];
	  VType *ct = nullptr;
	  if (x->kind == E_INT && fu->kind == TK_INT)
	    {
	      Value v = lower_expr (fc, x);
	      if (v.ok () && TREE_CODE (v.t) == INTEGER_CST
		  && !int_fits_type_p (v.t, gcc_type (fu)))
		{
		  error_at (x->loc, "%E does not fit the range of %qs", v.t,
			    first->name.c_str ());
		  break;
		}
	      continue;
	    }
	  if (x->kind != E_CALL || !x->a
	      || (x->a->kind != E_TYPE && !is_type_expr (fc, x->a, &ct)))
	    continue;
	  VType *t = expr_type_quiet (fc, x);
	  if (t && t != first
	      && (unalias (t)->kind == TK_INT || unalias (t)->kind == TK_FLOAT))
	    {
	      error_at (x->loc, "the type of the last expression in the first "
			"match branch was an explicit %qs, not %qs",
			first->name.c_str (), t->name.c_str ());
	      break;
	    }
	}
      return nullptr;
    }
  if (tails[0]->kind != E_INT)
    return nullptr;
  for (size_t i = 1; i < tails.size (); i++)
    {
      Expr *x = tails[i];
      VType *ct = nullptr;
      if (x->kind != E_CALL || !x->a
	  || (x->a->kind != E_TYPE && !is_type_expr (fc, x->a, &ct)))
	continue;
      VType *t = expr_type_quiet (fc, x);
      if (t && (unalias (t)->kind == TK_INT || unalias (t)->kind == TK_FLOAT)
	  && t != bt.int_ && t != bt.i32)
	error_at (x->loc, "the type of the last expression of the first "
		  "match branch was %<int literal%>, which is not compatible "
		  "with %qs", t->name.c_str ());
      break;
    }
  for (size_t i = 1; i < tails.size (); i++)
    {
      if (tails[i]->kind == E_INT)
	continue;
      VType *t = expr_type_quiet (fc, tails[i]);
      if (t == bt.i32 || t == bt.i64 || t == bt.i128 || t == bt.u32
	  || t == bt.u64 || t == bt.u128 || t == bt.int_ || t == bt.uint
	  || t == bt.rune)
	return t;
      return nullptr;
    }
  return nullptr;
}

/* Whether the value of block B is a float literal.  */

static bool
float_lit_value (Block *b)
{
  if (!b || b->stmts.empty () || b->stmts.back ()->kind != S_EXPR
      || !b->stmts.back ()->expr)
    return false;
  Expr *x = strip_parens (b->stmts.back ()->expr);
  if (x->kind == E_PREFIX && x->op == T_MINUS && x->a)
    x = strip_parens (x->a);
  return x->kind == E_FLOAT;
}

static void
branch_value (FnCtx &fc, Block *body, IfResult &res, bool as_stmt,
	      VType *expected)
{
  if (as_stmt)
    {
      /* What a branch that leaves the function assigns to a variable is
	 not what it holds afterwards.  */
      std::vector<LocalVar *> unshared;
      if (leaves_function (fc, body))
	for (auto &sc : fc.scopes)
	  for (auto &v : sc.vars)
	    if (v.second && v.second->is_mut && !v.second->aliases_immutable)
	      unshared.push_back (v.second);
      if (!fc.scopes.empty ())
	fc.scopes.back ().is_block = true;
      lower_stmts (fc, body ? body->stmts : std::vector<Stmt *> (), 0);
      for (LocalVar *lv : unshared)
	lv->aliases_immutable = false;
      return;
    }
  VType *want = res.type ? res.type : expected;
  /* `.blue` after a branch of `Color.red`, where the value is of a sum
     with several enums, or of no type yet.  */
  if (res.enum_hint && (!want || unalias (want)->kind == TK_SUM)
      && body && !body->stmts.empty () && body->stmts.back ()->kind == S_EXPR
      && body->stmts.back ()->expr
      && body->stmts.back ()->expr->kind == E_ENUM_VAL)
    want = res.enum_hint;
  /* As with the official compiler, where nothing else gives the type of
     several values, the options and the results among those of another
     branch are not made of their payloads: only `none`, an error, or
     another option or result goes there.  */
  if (res.type && !expected && !res.slots_wrap
      && unalias (res.type)->kind == TK_TUPLE && body
      && !body->stmts.empty () && body->stmts.back ()->kind == S_EXPR
      && body->stmts.back ()->expr
      && strip_parens (body->stmts.back ()->expr)->kind == E_TUPLE)
    {
      VType *tt = unalias (res.type);
      Expr *x = strip_parens (body->stmts.back ()->expr);
      for (size_t i = 0; i < x->args.size () && i < tt->elems.size (); i++)
	{
	  VType *st = unalias (tt->elems[i]);
	  Expr *a = strip_parens (x->args[i]);
	  if ((st->kind != TK_OPTION && st->kind != TK_RESULT)
	      || a->kind == E_NONE)
	    continue;
	  VType *at = expr_type_quiet (fc, a);
	  if (!at || is_error (at))
	    continue;
	  VType *au = unalias (at);
	  if (au->kind == TK_OPTION || au->kind == TK_RESULT
	      || au->kind == TK_NONE
	      || (st->kind == TK_RESULT
		  && (au == unalias (bt.ierror)
		      || type_implements (at, unalias (bt.ierror)))))
	    continue;
	  error_at (a->loc, "cannot use %qs as %qs in branch value",
		    at->name.c_str (), tt->elems[i]->name.c_str ());
	  return;
	}
    }
  Expr *saved_tuple = fc.branch_tuple;
  Expr *tail = body && !body->stmts.empty ()
	       && body->stmts.back ()->kind == S_EXPR
	       ? body->stmts.back ()->expr : nullptr;
  if (tail)
    fc.branch_tuple = strip_parens (tail);
  Value v;
  int errors = errorcount;
  {
    WholeValue whole (fc, !want && body && body->stmts.size () == 1
			  ? tail : nullptr);
    v = lower_block_value (fc, body, want, false);
  }
  fc.branch_tuple = saved_tuple;
  if (v.noreturn)
    {
      res.noreturn_bodies.insert (body);
      return;
    }
  if (v.ok () && !res.enum_hint && unalias (v.type)->kind == TK_ENUM)
    res.enum_hint = v.type;
  if (!v.ok () || v.type->kind == TK_VOID)
    {
      if (v.t && v.t != error_mark_node)
	fc.add (v.t);
      if (v.type && v.type->kind == TK_VOID && errorcount == errors
	  && !block_exits (body) && !leaves_function (fc, body))
	res.void_bodies.push_back (body);
      return;
    }
  /* Whether the value is a character literal that is a byte.  */
  Expr *rx = tail ? strip_parens (tail) : nullptr;
  bool byte_rune = rx && rx->kind == E_CHAR && v.type->is_rune
		   && TREE_CODE (v.t) == INTEGER_CST
		   && compare_tree_int (v.t, 256) < 0;
  if (!res.var)
    {
      res.first_lit = v.type->kind == TK_INT_LIT;
      res.byte_runes = byte_rune;
      VType *t = res.type ? res.type : expected;
      if (!t || unalias (t)->kind == TK_INT_LIT
	  || unalias (t)->kind == TK_FLOAT_LIT)
	t = default_literal (v).type;
      if (v.type->kind == TK_NONE && !res.type && !expected)
	{
	  error_at (body->loc, "cannot infer the type of %<none%>");
	  return;
	}
      /* Another branch gives `none`.  */
      if (res.none_arm && !res.type && !expected
	  && unalias (t)->kind != TK_OPTION && unalias (t)->kind != TK_RESULT
	  && unalias (t)->kind != TK_TUPLE)
	t = option_of (t);
      res.type = t;
      res.var = fc.tmp_for (t);
    }
  else if (!expected || unalias (expected)->kind == TK_VOID)
    {
      if (res.promotes)
	promote_branches (fc, res, v);
      /* As V's documentation has it, a byte with such literals in the other
	 branches of an if is a byte.  */
      else if (res.byte_runes && v.type == bt.u8)
	retype_branches (fc, res, bt.u8);
      res.byte_runes &= byte_rune;
    }
  /* The official compiler has no uint as a float among the branches of a
     match.  */
  if (res.promotes && unalias (v.type) == bt.uint
      && unalias (res.type)->kind == TK_FLOAT && fc.subst.empty ())
    {
      error_at (body ? body->loc : UNKNOWN_LOCATION, "cannot use %qs as %qs "
		"in branch value; convert it explicitly",
		v.type->name.c_str (), res.type->name.c_str ());
      return;
    }
  /* Typed integers too, in an expression of numbers for a sum with an
     f64 (see promoted_arms), also in the ones nested in its branches.  */
  if (fc.promote_f64 > 0 && res.type && unalias (res.type) == bt.f64
      && v.ok ()
      && unalias (v.type)->kind == TK_INT)
    v = Value (fold_convert (gcc_type (bt.f64), v.t), bt.f64);
  /* As with the official compiler, the integer literals of the arms
     promote to f64 with a float literal of another, or for a sum without
     integers but with f64.  */
  if (v.type->kind == TK_INT_LIT && unalias (res.type)->kind == TK_SUM
      && sum_variant_index (unalias (res.type), bt.f64) >= 0
      && ((res.float_arms && !fc.returned_match)
	  || sum_variant_index (unalias (res.type), bt.int_) < 0))
    v = convert_to (fc, v, bt.f64, body ? body->loc : UNKNOWN_LOCATION);
  if (res.cut_floats && v.ok () && v.type->kind == TK_FLOAT_LIT && res.type
      && unalias (res.type)->kind == TK_INT)
    v = Value (fold_build1 (FIX_TRUNC_EXPR, gcc_type (res.type),
			    default_literal (v).t), res.type);
  /* As with the official compiler, a branch that gives an alias makes it
     the type of the ones before it that give the type that it names.  */
  if (!expected && v.type->kind == TK_ALIAS && res.type->kind != TK_ALIAS
      && unalias (v.type) == res.type
      && (res.type->kind == TK_INT || res.type->kind == TK_FLOAT
	  || res.type->kind == TK_STRING))
    res.type = v.type;
  /* As with the official compiler, as where a value is assigned: a
     fixed array where an array is expected is a copy of its elements.  */
  v = convert_to (fc, v, res.type, body ? body->loc : UNKNOWN_LOCATION,
		  "branch value");
  if (!v.ok ())
    return;
  res.any_value = true;
  tree set = build2 (MODIFY_EXPR, TREE_TYPE (res.var), res.var, v.t);
  fc.add (set);
  res.sets.push_back (set);
}

static tree guard_condition (FnCtx &fc, IfBranch &br, Value *payload,
			     tree *err_out, VType **payload_type,
			     bool *map_lookup = nullptr);

/* Whether the guard BR binds `mut v` to the payload that a `mut a ?T`
   parameter refers to, as the official compiler does: changes through v
   reach the caller's option.  A generic body, as with the official
   compiler, guards such a parameter also where `!= none` narrows it.  */

static bool
guard_binds_ref (FnCtx &fc, IfBranch &br)
{
  if (!br.is_guard || br.guard_vars.size () != 1 || !br.guard_mut[0]
      || br.guard_vars[0] == "_")
    return false;
  Expr *x = strip_parens (br.cond);
  if (x->kind != E_IDENT)
    return false;
  if (const SmartCast *sc = fc.find_cast (x->name))
    if (fc.subst.empty () || unalias (sc->from)->kind != TK_OPTION)
      return false;
  LocalVar *lv = fc.lookup_var (x->name);
  if (!lv || !(lv->is_mut_param || lv->captured_ref) || !lv->is_ref)
    return false;
  VType *t = unalias (lv->type);
  return t->kind == TK_OPTION && unalias (t->elem)->kind != TK_VOID;
}

static void
lower_if_chain (FnCtx &fc, Expr *e, size_t i, IfResult &res, bool as_stmt,
		VType *expected)
{
  IfBranch &br = e->ifs[i];
  if (!br.cond)
    {
      fc.push_scope ();
      branch_value (fc, br.body, res, as_stmt, expected);
      fc.pop_scope ();
      return;
    }
  if (br.is_guard)
    {
      Value payload;
      tree err = NULL_TREE;
      VType *pt = nullptr;
      tree cond = guard_condition (fc, br, &payload, &err, &pt);
      if (cond == error_mark_node)
	return;
      fc.push_stmts ();
      fc.push_scope ();
      if (pt)
	{
	  VType *upt = unalias (pt);
	  if (br.guard_vars.size () > 1)
	    {
	      if (upt->kind != TK_TUPLE
		  || upt->elems.size () != br.guard_vars.size ())
		error_at (br.loc, "the guard expression does not produce %u "
				  "values", (unsigned) br.guard_vars.size ());
	      else
		{
		  tree tmp = save_to_tmp (fc, payload.t);
		  tree f = TYPE_FIELDS (TREE_TYPE (tmp));
		  for (size_t k = 0; k < br.guard_vars.size ();
		       k++, f = DECL_CHAIN (f))
		    {
		      if (br.guard_vars[k] == "_")
			continue;
		      check_shadowing (fc, br.guard_vars[k],
				       k < br.guard_locs.size ()
				       ? br.guard_locs[k] : br.loc,
				       ShadowKind::guard, upt->elems[k]);
		      /* On the heap if its address escapes.  */
		      v_declare_local (fc, br.guard_vars[k], upt->elems[k],
				       build3 (COMPONENT_REF, TREE_TYPE (f),
					       tmp, f, NULL_TREE),
				       br.guard_mut[k], br.loc);
		    }
		}
	    }
	  else if (br.guard_vars[0] != "_" && guard_binds_ref (fc, br))
	    {
	      check_shadowing (fc, br.guard_vars[0],
			       br.guard_locs.empty () ? br.loc
			       : br.guard_locs[0], ShadowKind::guard, pt);
	      tree ptrt = build_pointer_type (gcc_type (pt));
	      tree v = fc.make_var (ptrt, br.guard_vars[0].c_str ());
	      fc.add (build2 (MODIFY_EXPR, ptrt, v,
			      build_fold_addr_expr (payload.t)));
	      LocalVar *lv = fc.declare (br.guard_vars[0], pt, v, true,
					 br.loc);
	      lv->is_ref = true;
	      lv->is_mut_param = true;
	    }
	  else if (br.guard_vars[0] != "_")
	    {
	      check_shadowing (fc, br.guard_vars[0],
			       br.guard_locs.empty () ? br.loc
			       : br.guard_locs[0], ShadowKind::guard, pt);
	      /* On the heap if its address escapes, as with the official
		 compiler.  */
	      v_declare_local (fc, br.guard_vars[0], pt, payload.t,
			       br.guard_mut[0], br.loc);
	    }
	}
      branch_value (fc, br.body, res, as_stmt, expected);
      fc.pop_scope ();
      tree then_t = fc.pop_stmts ();
      fc.push_stmts ();
      if (i + 1 < e->ifs.size ())
	{
	  fc.push_scope ();
	  /* As with the official compiler, only in a plain else: an else if
	     and what follows it see what `err` is outside.  */
	  if (err && !e->ifs[i + 1].cond)
	    v_declare_err (fc, err, br.loc);
	  lower_if_chain (fc, e, i + 1, res, as_stmt, expected);
	  fc.pop_scope ();
	}
      tree else_t = fc.pop_stmts ();
      fc.add (build3 (COND_EXPR, void_type_node, cond, then_t, else_t));
      return;
    }
  Value c = lower_expr (fc, br.cond, bt.bool_);
  c = convert_to (fc, c, bt.bool_, br.cond->loc, "if condition");
  if (!c.ok ())
    return;
  /* The option that `x == none` has none in the branch, or `x != none`
     in what follows it.  */
  std::string none_path;
  bool none_then = false;
  {
    Expr *x = strip_parens (br.cond);
    if (x->kind == E_INFIX && (x->op == T_EQ || x->op == T_NE)
	&& (x->a->kind == E_NONE || x->b->kind == E_NONE))
      {
	Expr *o = x->b->kind == E_NONE ? x->a : x->b;
	if (!expr_path (o, none_path))
	  none_path.clear ();
	none_then = x->op == T_EQ;
      }
  }
  fc.push_stmts ();
  fc.push_scope ();
  add_cond_smartcasts (fc, br.cond, true);
  if (!none_path.empty () && none_then)
    fc.none_places.push_back (none_path);
  branch_value (fc, br.body, res, as_stmt, expected);
  if (!none_path.empty () && none_then)
    fc.none_places.pop_back ();
  fc.pop_scope ();
  tree then_t = fc.pop_stmts ();
  fc.push_stmts ();
  if (i + 1 < e->ifs.size ())
    {
      fc.push_scope ();
      bool saved_else = fc.else_chain_casts;
      fc.else_chain_casts = true;
      add_cond_smartcasts (fc, br.cond, false);
      fc.else_chain_casts = saved_else;
      if (!none_path.empty () && !none_then)
	fc.none_places.push_back (none_path);
      lower_if_chain (fc, e, i + 1, res, as_stmt, expected);
      if (!none_path.empty () && !none_then)
	fc.none_places.pop_back ();
      fc.pop_scope ();
    }
  tree else_t = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node, c.t, then_t, else_t));
}

/* The type of the value of the branch B, lowered quietly, or null.  */

static VType *
branch_type_quiet (FnCtx &fc, Block *b)
{
  if (!b || b->stmts.empty () || b->stmts.back ()->kind != S_EXPR
      || !b->stmts.back ()->expr
      || strip_parens (b->stmts.back ()->expr)->kind == E_FN_LIT)
    return nullptr;
  if (b->stmts.size () == 1)
    return expr_type_quiet (fc, b->stmts.back ()->expr);
  diagnostics::buffer quiet (*global_dc);
  diagnostics::buffer *saved_buf = global_dc->get_diagnostic_buffer ();
  global_dc->set_diagnostic_buffer (&quiet);
  fc.push_stmts ();
  fc.push_scope ();
  bool saved_discard = fc.discard;
  fc.discard = true;
  Value v = lower_block_value (fc, b, nullptr, false);
  fc.discard = saved_discard;
  fc.pop_scope ();
  fc.pop_stmts ();
  global_dc->clear_diagnostic_buffer (quiet);
  global_dc->set_diagnostic_buffer (saved_buf);
  return v.ok () && !is_error (v.type) ? v.type : nullptr;
}

/* Whether a match expression of the branches BODIES for a value of
   EXPECTED is one of f64, as with the official compiler: EXPECTED is a
   sum with an f64, the branches give numbers, and one of them a float,
   to which the integers of the others promote; but for the value that a
   function returns.  */

static bool
promoted_arms (FnCtx &fc, const std::vector<Block *> &bodies,
	       VType *expected)
{
  if (fc.discard || fc.returned_match || !expected
      || unalias (expected)->kind != TK_SUM
      || sum_variant_index (unalias (expected), bt.f64) < 0)
    return false;
  bool any_float = false;
  for (Block *b : bodies)
    {
      if (block_exits (b))
	continue;
      VType *t = branch_type_quiet (fc, b);
      VType *u = t ? unalias (t) : nullptr;
      if (!u)
	return false;
      if (u->kind == TK_FLOAT || u->kind == TK_FLOAT_LIT)
	any_float = true;
      else if (!(u->kind == TK_INT_LIT
		 || (u->kind == TK_INT && !u->is_rune && t->kind != TK_ALIAS
		     && t != bt.char_)))
	return false;
    }
  return any_float;
}

/* Whether E tests the number of parameters of the method of a reflection
   loop: `method.args.len`, `method.params.len`.  */

static bool
mentions_arity (FnCtx &fc, Expr *e)
{
  if (!e)
    return false;
  if (e->kind == E_SELECTOR && e->name == "len" && e->a
      && e->a->kind == E_SELECTOR
      && (e->a->name == "args" || e->a->name == "params") && e->a->a
      && e->a->a->kind == E_IDENT)
    {
      auto it = fc.ct.find (e->a->a->name);
      if (it != fc.ct.end () && it->second.kind == "method")
	return true;
    }
  if (mentions_arity (fc, e->a) || mentions_arity (fc, e->b))
    return true;
  for (Expr *x : e->args)
    if (mentions_arity (fc, x))
      return true;
  return false;
}

/* Whether evaluating E calls or changes something.  */

static bool
calls_something (Expr *e)
{
  if (!e)
    return false;
  if (e->kind == E_CALL || e->kind == E_POSTFIX
      || calls_something (e->a) || calls_something (e->b)
      || calls_something (e->c))
    return true;
  for (Expr *x : e->args)
    if (calls_something (x))
      return true;
  return false;
}

/* What the condition E of an `if` in a reflection loop over methods is at
   compile time, where it compares the name of the method with a string:
   1 or 0, or -1 if only the program can tell.  */

static int
method_name_cond (FnCtx &fc, Expr *e)
{
  e = strip_parens (e);
  if (!e || e->kind != E_INFIX)
    return -1;
  if (e->op == T_AND || e->op == T_OR)
    {
      int stop = e->op == T_OR;
      int a = method_name_cond (fc, e->a), b = method_name_cond (fc, e->b);
      if (a == stop || (b == stop && !calls_something (e->a)))
	return stop;
      return a < 0 || b < 0 ? -1 : !stop;
    }
  if (e->op != T_EQ && e->op != T_NE)
    return -1;
  Expr *n = strip_parens (e->a), *o = strip_parens (e->b);
  if (n->kind == E_STRING)
    std::swap (n, o);
  if (n->kind != E_SELECTOR || n->name != "name" || !n->a
      || n->a->kind != E_IDENT || o->kind != E_STRING)
    return -1;
  auto it = fc.ct.find (n->a->name);
  std::string sn, so;
  if (it == fc.ct.end () || it->second.kind != "method"
      || !comptime_string (fc, n, sn) || !comptime_string (fc, o, so))
    return -1;
  return (sn == so) == (e->op == T_EQ);
}

Value
lower_if (FnCtx &fc, Expr *e, VType *expected, bool as_stmt)
{
  /* As with the official compiler, the branches for methods of other names
     in a reflection loop over methods are left out, with the calls in them
     that the method cannot take.  */
  if (!e->is_comptime && !fc.ct.empty ())
    {
      std::vector<IfBranch> ifs;
      bool folded = false;
      for (auto &br : e->ifs)
	{
	  int r = br.cond && !br.is_guard ? method_name_cond (fc, br.cond)
		  : -1;
	  folded |= r >= 0;
	  if (r == 0)
	    continue;
	  ifs.push_back (br);
	  if (r == 1)
	    {
	      ifs.back ().cond = nullptr;
	      break;
	    }
	}
      if (folded && ifs.empty ())
	return Value (build_empty_stmt (e->loc), bt.void_);
      if (folded)
	{
	  Expr *d = new Expr (*e);
	  d->ifs = ifs;
	  d->is_comptime = !ifs[0].cond;
	  return lower_if (fc, d, expected, as_stmt);
	}
    }
  /* The branches of an `if` that tests the number of parameters of a
     reflected method leave out the reflected calls that it cannot take,
     as V's documentation has it.  */
  struct ArityGuard
  {
    FnCtx &fc;
    bool on;
    ~ArityGuard () { if (on) fc.arity_guard--; }
  } guard { fc, false };
  if (!e->is_comptime && !fc.ct.empty ())
    for (auto &br : e->ifs)
      if (!guard.on && br.cond && !br.is_guard && mentions_arity (fc, br.cond))
	{
	  guard.on = true;
	  fc.arity_guard++;
	}
  if (e->is_comptime)
    {
      /* The narrowings of attributes to schemas of the conditions of the
	 branches before, which do not hold.  */
      std::vector<std::pair<std::string, VType *> > before;
      for (auto &br : e->ifs)
	{
	  if (!br.cond || eval_comptime_cond (fc, br.cond))
	    {
	      /* `$if attr is Schema` gives ATTR the fields of the schema
		 in the branch.  */
	      std::vector<std::pair<std::string, VType *> > saved;
	      saved.swap (before);
	      if (br.cond)
		narrow_attr_schemas (fc, br.cond, saved);
	      std::string bound = bind_ref_pattern (fc, br.cond);
	      Value r;
	      if (as_stmt)
		{
		  fc.add (lower_block (fc, br.body));
		  r = Value (build_empty_stmt (e->loc), bt.void_);
		}
	      else
		r = lower_block_value (fc, br.body, expected);
	      if (!bound.empty ())
		fc.subst.erase (bound);
	      for (size_t k = saved.size (); k-- > 0;)
		if (fc.ct.count (saved[k].first))
		  fc.ct[saved[k].first].schema = saved[k].second;
	      return r;
	    }
	  narrow_attr_schemas (fc, br.cond, before, false);
	}
      for (size_t k = before.size (); k-- > 0;)
	if (fc.ct.count (before[k].first))
	  fc.ct[before[k].first].schema = before[k].second;
      return Value (build_empty_stmt (e->loc), bt.void_);
    }
  IfResult res;
  res.cut_floats = flag_v_issue_compatible && e != fc.return_value;
  for (auto &br : e->ifs)
    if (float_lit_value (br.body))
      res.float_arms = true;
  if (!as_stmt)
    {
      std::vector<Block *> bodies;
      for (auto &br : e->ifs)
	bodies.push_back (br.body);
      res.type = none_branch_option (fc, bodies, expected, res);
      if (!res.type)
	res.type = sum_branch_type (fc, e, expected);
    }
  if (!as_stmt && expected && unalias (expected)->kind != TK_VOID)
    res.type = nullptr;
  lower_if_chain (fc, e, 0, res, as_stmt, as_stmt ? nullptr : expected);
  if (as_stmt)
    {
      /* `if x !is T { return }` narrows x afterwards, as with the official
	 compiler, where the branch leaves the function, unless another one
	 may replace x.  A condition with || narrows the sums that it tests:
	 the official compiler fails to compile the uses of options and
	 interfaces that one narrows.  */
      if (!e->ifs.empty () && !e->ifs[0].is_guard && e->ifs[0].cond
	  && leaves_function (fc, e->ifs[0].body))
	{
	  Expr *x = strip_parens (e->ifs[0].cond);
	  if (fc.scopes.empty ())
	    fc.push_scope ();
	  auto &casts = fc.scopes.back ().casts;
	  size_t n = casts.size ();
	  bool saved = fc.fallthrough_casts;
	  fc.fallthrough_casts = !(x->kind == E_INFIX && x->op == T_EQ
				   && x->a->kind == E_IDENT
				   && x->b->kind == E_NONE);
	  add_cond_casts (fc, e->ifs[0].cond, false, true);
	  fc.fallthrough_casts = saved;
	  if (x->kind == E_INFIX && x->op == T_OR)
	    weaken_casts (fc, n, true);
	  for (size_t i = casts.size (); i-- > n;)
	    for (size_t k = 1; k < e->ifs.size (); k++)
	      if (block_may_replace (fc, e->ifs[k].body, casts[i].path))
		{
		  casts.erase (casts.begin () + i);
		  break;
		}
	}
      /* So does `if x is T { ... } else { return }`, as with the official
	 compiler, where all other branches leave the function, unless the
	 body may replace x.  */
      bool others_leave = e->ifs.size () > 1 && !e->ifs.back ().cond;
      for (size_t i = 1; i < e->ifs.size (); i++)
	others_leave &= leaves_function (fc, e->ifs[i].body);
      if (others_leave && !e->ifs[0].is_guard && e->ifs[0].cond
	  && !block_exits (e->ifs[0].body) && !fc.scopes.empty ())
	{
	  auto &casts = fc.scopes.back ().casts;
	  size_t n = casts.size ();
	  bool saved = fc.fallthrough_casts;
	  fc.fallthrough_casts = true;
	  add_cond_casts (fc, e->ifs[0].cond, true, false);
	  fc.fallthrough_casts = saved;
	  for (size_t i = casts.size (); i-- > n;)
	    if (block_may_replace (fc, e->ifs[0].body, casts[i].path))
	      casts.erase (casts.begin () + i);
	}
      return Value (build_empty_stmt (e->loc), bt.void_);
    }
  if (!res.var)
    {
      Value v (build_empty_stmt (e->loc), bt.void_);
      bool all_exit = true;
      for (auto &br : e->ifs)
	if (!block_exits (br.body) && !res.noreturn_bodies.count (br.body))
	  all_exit = false;
      v.noreturn = all_exit && e->ifs.back ().cond == nullptr;
      return v;
    }
  if (e->ifs.back ().cond)
    error_at (e->loc, "%<if%> expression needs an %<else%> branch");
  else if (refuse_void_branches (res, e, "if"))
    return error_value ();
  Value r (res.var, res.type);
  return r;
}

/* As with the official compiler, a lookup in a map or an array of options
   unwraps the option too: where the element FOUND is an option, the
   condition that it is there and not none, with *PAYLOAD and
   *PAYLOAD_TYPE its value.  */

static tree
unwrap_option_elem (tree found, Value *payload, VType **payload_type)
{
  VType *u = unalias (*payload_type);
  if (u->kind != TK_OPTION || !u->elem || unalias (u->elem)->kind == TK_VOID)
    return found;
  tree o = payload->t;
  *payload = Value (opt_data (o), u->elem);
  payload->lvalue = true;
  *payload_type = u->elem;
  return build2 (TRUTH_ANDIF_EXPR, boolean_type_node, found,
		 build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			 build_int_cst (unsigned_char_type_node, 0)));
}

/* The condition of an if guard; sets *PAYLOAD to the unwrapped value.  */

static tree
guard_condition (FnCtx &fc, IfBranch &br, Value *payload, tree *err_out,
		 VType **payload_type, bool *map_lookup)
{
  Expr *x = br.cond;
  /* Map and array lookups.  */
  if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE)
    {
      Value base = lower_expr (fc, x->a);
      if (!base.ok ())
	return error_mark_node;
      while (unalias (base.type)->kind == TK_PTR)
	base = deref (base);
      VType *t = unalias (base.type);
      if (t->kind == TK_MAP)
	{
	  if (map_lookup)
	    *map_lookup = true;
	  Value key = lower_expr (fc, x->b, t->elem);
	  key = map_key_value (fc, key, t->elem, x->b->loc);
	  if (!key.ok ())
	    return error_mark_node;
	  tree kp = map_key_ptr (fc, key, t->elem);
	  tree p = save_to_tmp (fc, build_call_n (rt ("__v_map_get"), 2,
						  base.t, kp));
	  tree vpt = build_pointer_type (gcc_type (t->elem2));
	  *payload = Value (build_simple_mem_ref (fold_convert (vpt, p)),
			    t->elem2);
	  *payload_type = t->elem2;
	  return unwrap_option_elem (build2 (NE_EXPR, boolean_type_node, p,
					     null_pointer_node),
				     payload, payload_type);
	}
      if (t->kind == TK_ARRAY)
	{
	  Value idx = lower_expr (fc, x->b, bt.int_);
	  if (!idx.ok ())
	    return error_mark_node;
	  tree a = save_to_tmp (fc, base.t);
	  /* The guards of ifs of the official compiler take no negative
	     index, but its or blocks do.  */
	  if (x->flag && !(flag_v_issue_compatible && br.is_guard))
	    idx = Value (gated_index (fc, idx.t, arr_field (a, "len")),
			 bt.int_);
	  idx = index_value (fc, idx, x->b->loc);
	  if (!idx.ok ())
	    return error_mark_node;
	  tree i = save_to_tmp (fc, idx.t);
	  Value el = index_array (fc, Value (a, base.type), Value (i, bt.int_),
				  x->loc, false);
	  *payload = el;
	  *payload_type = t->elem;
	  return unwrap_option_elem (build2 (TRUTH_ANDIF_EXPR,
					     boolean_type_node,
					     build2 (GE_EXPR, boolean_type_node,
						     i, isize_cst (0)),
					     build2 (LT_EXPR, boolean_type_node,
						     i, arr_field (a, "len"))),
				     payload, payload_type);
	}
      /* A byte of a string, as with the official compiler.  */
      if (t->kind == TK_STRING)
	{
	  Value idx = lower_expr (fc, x->b, bt.int_);
	  if (!idx.ok ())
	    return error_mark_node;
	  tree str = save_to_tmp (fc, base.t);
	  if (x->flag && !(flag_v_issue_compatible && br.is_guard))
	    idx = Value (gated_index (fc, idx.t, str_field (str, "len")),
			 bt.int_);
	  idx = index_value (fc, idx, x->b->loc);
	  if (!idx.ok ())
	    return error_mark_node;
	  tree i = save_to_tmp (fc, idx.t);
	  tree ok = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
			    build2 (GE_EXPR, boolean_type_node, i,
				    isize_cst (0)),
			    build2 (LT_EXPR, boolean_type_node, i,
				    str_field (str, "len")));
	  tree u8p = build_pointer_type (gcc_type (bt.u8));
	  tree p = fold_build_pointer_plus (fold_convert (u8p,
							  str_field (str,
								     "str")),
					    fold_convert (sizetype, i));
	  /* Read only where the index is in range.  */
	  tree b = fc.tmp (gcc_type (bt.u8));
	  fc.add (build3 (COND_EXPR, void_type_node, ok,
			  build2 (MODIFY_EXPR, TREE_TYPE (b), b,
				  build_simple_mem_ref (p)),
			  build2 (MODIFY_EXPR, TREE_TYPE (b), b,
				  build_int_cst (TREE_TYPE (b), 0))));
	  *payload = Value (b, bt.u8);
	  *payload_type = bt.u8;
	  return ok;
	}
    }
  if (x->kind == E_PREFIX && x->op == T_ARROW)
    {
      Value ch = lower_expr (fc, x->a);
      if (!ch.ok () || unalias (ch.type)->kind != TK_CHAN)
	return error_mark_node;
      VType *et = unalias (ch.type)->elem;
      tree out = fc.tmp_for (et);
      v_mark_addressable (out);
      tree st = build_call_n (rt ("__v_chan_pop"), 2, ch.t,
			      build_fold_addr_expr (out));
      *payload = Value (out, et);
      *payload_type = et;
      return build2 (EQ_EXPR, boolean_type_node, st, integer_zero_node);
    }
  /* An option field or global that `!= none` narrows is unwrapped as it
     is declared, as V's documentation and the official compiler have it,
     and so is a local that a condition before in the same if chain
     narrows, but not one that an enclosing if narrows.  */
  std::string saved_uncast = fc.uncast_path;
  {
    std::string opath;
    Expr *sx = strip_parens (x);
    bool local = sx->kind == E_IDENT && fc.lookup_var (sx->name);
    if (expr_path (x, opath) && fc.find_cast (opath))
      for (auto &sc : fc.scopes)
	for (auto &c : sc.casts)
	  if (c.path == opath && unalias (c.from)->kind == TK_OPTION
	      && (!local || c.in_else_chain))
	    fc.uncast_path = opath;
  }
  bool by_ref = guard_binds_ref (fc, br);
  if (by_ref)
    fc.uncast_path = strip_parens (x)->name;
  Value v = by_ref ? lower_lvalue (fc, x) : lower_expr (fc, x);
  fc.uncast_path = saved_uncast;
  if (!v.ok ())
    return error_mark_node;
  VType *t = unalias (v.type);
  if (t->kind != TK_OPTION && t->kind != TK_RESULT)
    {
      error_at (x->loc, "if guard expression must be an option, a result, a "
			"map or array lookup or a channel receive, not %qs",
		v.type->name.c_str ());
      return error_mark_node;
    }
  /* What the option refers to, when the binding refers to it.  */
  if (by_ref && v.mut_opt)
    {
      tree p = mut_opt_payload (fc, v.mut_opt, v.type);
      *payload = Value (build_simple_mem_ref (p), t->elem);
      *payload_type = t->elem;
      return build2 (NE_EXPR, boolean_type_node, p,
		     build_zero_cst (TREE_TYPE (p)));
    }
  /* The option itself, when the binding refers to its payload.  */
  tree o = by_ref ? v.t : save_to_tmp (fc, v.t);
  if (unalias (t->elem)->kind != TK_VOID)
    {
      *payload = Value (opt_data (o), t->elem);
      *payload_type = t->elem;
    }
  if (t->kind == TK_RESULT)
    *err_out = res_err (o);
  return build2 (EQ_EXPR, boolean_type_node, opt_state (o),
		 build_int_cst (unsigned_char_type_node, 0));
}

/* ---------------------------------------------------------------------
   match.  */

/* The value of the constant pattern P of a match on a T, lowered quietly,
   if it is an integer constant.  */

static bool
pattern_constant (FnCtx &fc, Expr *p, VType *t, long long *out)
{
  diagnostics::buffer quiet (*global_dc);
  diagnostics::buffer *saved_buf = global_dc->get_diagnostic_buffer ();
  global_dc->set_diagnostic_buffer (&quiet);
  fc.push_stmts ();
  bool saved_discard = fc.discard;
  fc.discard = true;
  Value v = lower_expr (fc, p, t);
  fc.discard = saved_discard;
  fc.pop_stmts ();
  global_dc->clear_diagnostic_buffer (quiet);
  global_dc->set_diagnostic_buffer (saved_buf);
  if (!v.ok ())
    return false;
  tree c = fold (v.t);
  STRIP_NOPS (c);
  if (TREE_CODE (c) != INTEGER_CST)
    return false;
  *out = (long long) tree_to_shwi (c);
  return true;
}

/* As with the official compiler, a match without else on an enum, a
   sum or a bool must have a branch for each of their values: report the
   ones that E leaves out, on a subject of type ST.  */

static void
check_exhaustive (FnCtx &fc, Expr *e, VType *st)
{
  for (auto &br : e->matches)
    if (br.is_else)
      return;
  std::vector<std::string> missing;
  if (st->kind == TK_ENUM && st->en)
    {
      resolve_enum (st);
      if (st->en->is_flag)
	{
	  error_at (e->loc, "match must be exhaustive (add %<else {}%> at "
		    "the end)");
	  return;
	}
      std::set<long long> seen;
      for (auto &br : e->matches)
	for (Expr *p : br.patterns)
	  {
	    long long v;
	    if (p->kind == E_RANGE)
	      {
		long long lo, hi;
		if (pattern_constant (fc, p->a, st, &lo)
		    && pattern_constant (fc, p->b, st, &hi))
		  for (size_t i = 0; i < st->en->values.size (); i++)
		    if (st->en->values[i] >= lo
			&& (p->flag ? st->en->values[i] <= hi
				    : st->en->values[i] < hi))
		      seen.insert (st->en->values[i]);
	      }
	    else if (pattern_constant (fc, p, st, &v))
	      seen.insert (v);
	    else
	      /* What the compiler does not know covers what it may.  */
	      return;
	  }
      for (size_t i = 0; i < st->en->names.size (); i++)
	if (!seen.count (st->en->values[i]))
	  missing.push_back ("." + st->en->names[i]);
    }
  else if (st->kind == TK_SUM)
    {
      std::set<std::pair<VType *, int> > seen;
      for (auto &br : e->matches)
	for (Expr *p : br.patterns)
	  {
	    VType *t = nullptr;
	    int variant = -1;
	    if (!type_pattern (fc, p, st, &t, &variant))
	      return;
	    VariantPath np;
	    if (variant >= 0)
	      seen.insert (std::make_pair (st, variant));
	    else if (t && nested_variant_path (st, t, np))
	      seen.insert (np.back ());
	    else
	      return;
	  }
      std::function<bool (VType *, int)> covered = [&] (VType *s, int depth) {
	const std::vector<VType *> &vs = sum_variants (s);
	for (size_t i = 0; i < vs.size (); i++)
	  if (!seen.count (std::make_pair (s, (int) i))
	      && !(vs[i] && unalias (vs[i])->kind == TK_SUM && depth < 8
		   && unalias (vs[i]) != s
		   && covered (unalias (vs[i]), depth + 1)))
	    return false;
	return true;
      };
      const std::vector<VType *> &vs = sum_variants (st);
      for (size_t i = 0; i < vs.size (); i++)
	if (!seen.count (std::make_pair (st, (int) i))
	    && !(vs[i] && unalias (vs[i])->kind == TK_SUM
		 && unalias (vs[i]) != st && covered (unalias (vs[i]), 1)))
	  {
	    const std::vector<std::string> &names = sum_variant_names (st);
	    missing.push_back (i < names.size () && !names[i].empty ()
			       ? names[i] : vs[i] ? vs[i]->name : "?");
	  }
    }
  else if (st->kind == TK_BOOL)
    {
      bool t = false, f = false;
      for (auto &br : e->matches)
	for (Expr *p : br.patterns)
	  {
	    Expr *x = p;
	    while (x->kind == E_PAREN)
	      x = x->a;
	    if (x->kind == E_BOOL)
	      (x->flag ? t : f) = true;
	  }
      if (!t)
	missing.push_back ("true");
      if (!f)
	missing.push_back ("false");
    }
  if (missing.empty ())
    return;
  std::string list;
  for (size_t i = 0; i < missing.size (); i++)
    list += (i ? ", `" : "`") + missing[i] + "`";
  error_at (e->loc, "match must be exhaustive (add match branches for: %s "
	    "or %<else {}%> at the end)", list.c_str ());
}

/* Whether the block B has a label, which names one place.  */

static bool
has_label (Block *b)
{
  if (b)
    for (Stmt *s : b->stmts)
      if (s->kind == S_LABEL || has_label (s->body))
	return true;
  return false;
}

Value
lower_match (FnCtx &fc, Expr *e, VType *expected, bool as_stmt)
{
  if (Expr *ce = comptime_type_match (fc, e))
    {
      Value v = lower_expr (fc, ce, expected);
      if (!as_stmt)
	return v;
      if (v.t && v.t != error_mark_node)
	fc.add (v.t);
      return Value ();
    }
  if (!as_stmt)
    {
      std::vector<Block *> bodies;
      for (auto &br : e->matches)
	bodies.push_back (br.body);
      bool returned = fc.returned_match;
      fc.returned_match = false;
      bool promote = !returned && promoted_arms (fc, bodies, expected);
      fc.returned_match = returned;
      if (promote)
	{
	  fc.promote_f64++;
	  Value v = lower_match (fc, e, bt.f64, as_stmt);
	  fc.promote_f64--;
	  return v.ok () ? convert_to (fc, v, expected, e->loc) : v;
	}
    }
  Value subj;
  bool is_path = false;
  {
    std::string p;
    is_path = expr_path (e->a, p);
  }
  if (is_path)
    {
      /* The subject is read, as a place for its smart casts: `match s[i]`
	 reads a byte of a string.  A sum or an interface that a smart cast
	 narrows to another type, a match on whose types makes no sense,
	 is matched itself, as with the official compiler.  */
      std::string p;
      expr_path (e->a, p);
      std::string saved_uncast = fc.uncast_path;
      if (const SmartCast *sc = fc.find_cast (p))
	{
	  VType *to = unalias (sc->to);
	  Expr *first = nullptr;
	  for (auto &br : e->matches)
	    if (!br.is_else && !br.patterns.empty ())
	      {
		first = br.patterns[0];
		break;
	      }
	  VType *pt = nullptr;
	  if (to->kind != TK_SUM && to->kind != TK_IFACE && first
	      && first->kind != E_NONE && is_type_expr (fc, first, &pt) && pt)
	    fc.uncast_path = p;
	}
      {
	OtherPlaces others (fc);
	fc.lvalue_for_read = true;
	fc.receiver_changes = e->a->is_mut;
	subj = lower_lvalue (fc, e->a);
      }
      fc.uncast_path = saved_uncast;
    }
  else
    subj = lower_expr (fc, e->a);
  if (!subj.ok ())
    return error_value ();
  /* Through references, also to references, to a sum or an
     interface.  */
  while (unalias (subj.type)->kind == TK_PTR
	 && (pointee_kind (subj.type) == TK_SUM
	     || pointee_kind (subj.type) == TK_IFACE))
    subj = deref (subj);
  VType *st = unalias (subj.type);
  bool type_match = st->kind == TK_SUM || st->kind == TK_IFACE;
  if (!fc.discard)
    check_exhaustive (fc, e, st);
  /* As with the official compiler, a branch of several types is one for each
     of them, with the subject of that type.  */
  Expr split;
  if (type_match && is_path)
    {
      split = *e;
      split.matches.clear ();
      for (auto &br : e->matches)
	{
	  bool types = !br.is_else && br.patterns.size () > 1
		       && br.bind_name.empty () && !has_label (br.body);
	  for (Expr *p : br.patterns)
	    {
	      VType *pt = nullptr;
	      int variant;
	      types = types && type_pattern (fc, p, subj.type, &pt, &variant)
		      && pt && unalias (pt)->kind != TK_VOID;
	    }
	  if (!types)
	    {
	      split.matches.push_back (br);
	      continue;
	    }
	  for (Expr *p : br.patterns)
	    {
	      MatchBranch one = br;
	      one.patterns.assign (1, p);
	      split.matches.push_back (one);
	    }
	}
      e = &split;
    }
  /* What is wrong with the body of a branch is reported for the first of its
     types alone.  */
  std::set<Block *> wrong;
  if (subj.type->kind == TK_INT_LIT)
    subj = default_literal (subj);
  tree s = subj.t;
  if (!subj.lvalue || TREE_SIDE_EFFECTS (s))
    s = save_to_tmp (fc, s);
  Value sv (s, subj.type);
  sv.lvalue = subj.lvalue;
  sv.is_mut = subj.is_mut;
  if (type_match && !DECL_P (s))
    v_mark_addressable (s);
  IfResult res;
  for (auto &br : e->matches)
    if (float_lit_value (br.body))
      res.float_arms = true;
  if (!as_stmt)
    {
      std::vector<Block *> bodies;
      for (auto &br : e->matches)
	bodies.push_back (br.body);
      res.type = none_branch_option (fc, bodies, expected, res);
      if (!res.type && (!expected || unalias (expected)->kind == TK_VOID))
	{
	  res.type = literal_first_match_type (fc, e);
	  res.promotes = !res.type;
	}
    }
  /* Exhaustive matches without else: the last branch needs no test.  */
  bool has_else = false;
  for (auto &br : e->matches)
    if (br.is_else)
      has_else = true;
  auto branch = [&] (Block *b) {
    if (wrong.count (b))
      return;
    int errors = errorcount;
    branch_value (fc, b, res, as_stmt, expected);
    if (errorcount > errors)
      wrong.insert (b);
  };
  std::function<void (size_t)> chain = [&] (size_t i) {
    if (i >= e->matches.size ())
      return;
    MatchBranch &br = e->matches[i];
    bool last_exhaustive = !has_else && i + 1 == e->matches.size ()
			   && (type_match || st->kind == TK_ENUM);
    if (br.is_else || last_exhaustive)
      {
	fc.push_scope ();
	/* The last branch of several variants narrows the subject to them
	   too, for the fields that they share.  */
	if (last_exhaustive && type_match && st->kind == TK_SUM
	    && br.patterns.size () > 1)
	  {
	    std::vector<int> vars;
	    for (Expr *p : br.patterns)
	      {
		VType *t = nullptr;
		int variant = -1;
		if (type_pattern (fc, p, subj.type, &t, &variant) && variant >= 0)
		  vars.push_back (variant);
	      }
	    std::string path;
	    if (vars.size () == br.patterns.size () && expr_path (e->a, path))
	      fc.scopes.back ().variant_sets[path] = vars;
	  }
	if (last_exhaustive && type_match && br.patterns.size () == 1)
	  {
	    VType *t = nullptr;
	    int variant = -1;
	    VariantPath np;
	    if (type_pattern (fc, br.patterns[0], subj.type, &t, &variant)
		&& t && unalias (t)->kind != TK_VOID && variant < 0
		&& st->kind == TK_SUM && nested_variant_path (st, t, np))
	      {
		fc.match_casts = true;
		for (size_t k = 0; k < np.size (); k++)
		  push_cast (fc, e->a, np[k].first,
			     k + 1 < np.size () ? np[k + 1].first : t,
			     np[k].second);
		fc.match_casts = false;
	      }
	    else if (type_pattern (fc, br.patterns[0], subj.type, &t, &variant)
		&& t && unalias (t)->kind != TK_VOID)
	      {
		fc.match_casts = true;
		push_cast (fc, e->a, unalias (subj.type), t, variant);
		fc.match_casts = false;
		if (!br.bind_name.empty () && variant >= 0)
		  {
		    SmartCast c;
		    c.from = subj.type;
		    c.to = t;
		    c.variant = variant;
		    Value pv = smartcast_value (fc, sv, c);
		    v_declare_local (fc, br.bind_name, t, pv.t, false,
				     br.loc);
		  }
	      }
	  }
	branch (br.body);
	fc.pop_scope ();
	return;
      }
    tree cond = NULL_TREE;
    VType *cast_to = nullptr;
    int cast_variant = -1;
    VariantPath nested_cast;
    VType *nested_to = nullptr;
    std::vector<int> branch_variants;
    for (Expr *p : br.patterns)
      {
	tree c = NULL_TREE;
	if (type_match)
	  {
	    VType *t = nullptr;
	    int variant = -1;
	    if (!type_pattern (fc, p, subj.type, &t, &variant))
	      {
		error_at (p->loc, "expected a type in a match on %qs",
			  subj.type->name.c_str ());
		continue;
	      }
	    int nsum_idx = -1;
	    Value nsum = st->kind == TK_SUM ? Value ()
			 : narrowed_sum (fc, e->a, t, &nsum_idx);
	    VariantPath np;
	    if (st->kind == TK_SUM && variant < 0
		&& nested_variant_path (st, t, np))
	      {
		/* A variant of a variant that is a sum itself.  */
		c = nested_variant_test (s, np);
		if (br.patterns.size () == 1)
		  {
		    nested_cast = np;
		    nested_to = t;
		  }
		t = bt.void_;
	      }
	    else if (st->kind == TK_SUM)
	      {
		if (variant < 0)
		  {
		    error_at (p->loc, "%qs is not a variant of %qs",
			      t->name.c_str (), subj.type->name.c_str ());
		    continue;
		  }
		c = build2 (EQ_EXPR, boolean_type_node,
			    component (s, "_typ"),
			    build_int_cst (unsigned_type_node, variant));
		branch_variants.push_back (variant);
	      }
	    else if (nsum.ok ())
	      {
		/* A variant of the sum that a smart cast narrows to an
		   interface tests the sum's tag.  */
		variant = nsum_idx;
		tree ss = nsum.lvalue ? nsum.t : save_to_tmp (fc, nsum.t);
		c = build2 (EQ_EXPR, boolean_type_node, component (ss, "_typ"),
			    build_int_cst (unsigned_type_node, variant));
		/* The branch narrows the interface further.  */
		variant = -1;
	      }
	    else
	      {
		VType *ct = unalias (t)->kind == TK_PTR ? t->elem : t;
		/* As with the official compiler, only a type that implements
		   the interface may be what it holds.  */
		std::string why;
		if (unalias (ct)->kind != TK_IFACE && unalias (ct)->kind != TK_NONE
		    && !type_implements (ct, st, &why))
		  {
		    error_at (p->loc, "%qs does not implement interface %qs: %s",
			      t->name.c_str (), subj.type->name.c_str (),
			      why.c_str ());
		    continue;
		  }
		if (unalias (ct)->kind == TK_IFACE)
		  c = iface_holds_iface (s, st, ct);
		else
		  {
		    tree itab = fold_convert (build_pointer_type
					      (ptr_type_node),
					      component (s, "_itab"));
		    c = build2 (TRUTH_ANDIF_EXPR, boolean_type_node,
				build2 (NE_EXPR, boolean_type_node,
					fold_convert (ptr_type_node,
						      component (s, "_itab")),
					null_pointer_node),
				iface_holds_type (build_simple_mem_ref (itab),
						  ct));
		  }
	      }
	    if (br.patterns.size () == 1)
	      {
		cast_to = t;
		cast_variant = variant;
	      }
	  }
	else if (p->kind == E_RANGE)
	  {
	    Value lo = lower_expr (fc, p->a, sv.type);
	    Value hi = lower_expr (fc, p->b, sv.type);
	    if (!lo.ok () || !hi.ok ())
	      continue;
	    Value c1 = build_compare (fc, T_GE, sv, lo, p->loc);
	    Value c2 = build_compare (fc, p->flag ? T_LE : T_LT, sv, hi,
				      p->loc);
	    if (!c1.ok () || !c2.ok ())
	      continue;
	    c = build2 (TRUTH_ANDIF_EXPR, boolean_type_node, c1.t, c2.t);
	  }
	else
	  {
	    Value pv = lower_expr (fc, p, sv.type);
	    if (!pv.ok ())
	      continue;
	    if (unalias (sv.type)->kind == TK_BOOL
		&& e->a->kind == E_BOOL)
	      {
		pv = convert_to (fc, pv, bt.bool_, p->loc);
		if (!pv.ok ())
		  continue;
		c = e->a->flag ? pv.t
			       : build1 (TRUTH_NOT_EXPR, boolean_type_node,
					 pv.t);
	      }
	    else
	      {
		Value eq = build_eq (fc, sv, pv, p->loc, false);
		if (!eq.ok ())
		  continue;
		c = eq.t;
	      }
	  }
	if (c)
	  cond = cond ? build2 (TRUTH_ORIF_EXPR, boolean_type_node, cond, c)
		      : c;
      }
    if (!cond)
      cond = boolean_false_node;
    fc.push_stmts ();
    fc.push_scope ();
    /* A branch of several variants narrows the subject to them, for the
       fields that they all have.  */
    if (type_match && st->kind == TK_SUM && br.patterns.size () > 1
	&& branch_variants.size () == br.patterns.size ())
      {
	std::string path;
	if (expr_path (e->a, path))
	  fc.scopes.back ().variant_sets[path] = branch_variants;
      }
    fc.match_casts = true;
    for (size_t k = 0; k < nested_cast.size (); k++)
      push_cast (fc, e->a, nested_cast[k].first,
		 k + 1 < nested_cast.size () ? nested_cast[k + 1].first
		 : nested_to, nested_cast[k].second);
    fc.match_casts = false;
    if (cast_to && unalias (cast_to)->kind != TK_VOID)
      {
	/* A named variant binds its payload to a name, and leaves the
	   subject as it is, as with the official V compiler.  */
	VType *us = unalias (subj.type);
	fc.match_casts = true;
	if (!(us->kind == TK_SUM && !sum_variant_names (us).empty ()))
	  push_cast (fc, e->a, us, cast_to, cast_variant);
	fc.match_casts = false;
	if (!br.bind_name.empty () && cast_variant >= 0)
	  {
	    SmartCast c;
	    c.from = subj.type;
	    c.to = cast_to;
	    c.variant = cast_variant;
	    Value pv = smartcast_value (fc, sv, c);
	    v_declare_local (fc, br.bind_name, cast_to, pv.t, false, br.loc);
	  }
      }
    branch (br.body);
    fc.pop_scope ();
    tree then_t = fc.pop_stmts ();
    fc.push_stmts ();
    chain (i + 1);
    tree else_t = fc.pop_stmts ();
    fc.add (build3 (COND_EXPR, void_type_node, cond, then_t, else_t));
  };
  /* Move the else branch to the end.  */
  std::stable_sort (e->matches.begin (), e->matches.end (),
		    [] (const MatchBranch &a, const MatchBranch &b) {
		      return !a.is_else && b.is_else;
		    });
  chain (0);
  if (as_stmt)
    return Value (build_empty_stmt (e->loc), bt.void_);
  if (!res.var)
    {
      Value v (build_empty_stmt (e->loc), bt.void_);
      bool all_exit = true;
      for (auto &br : e->matches)
	if (!block_exits (br.body) && !res.noreturn_bodies.count (br.body))
	  all_exit = false;
      v.noreturn = all_exit;
      return v;
    }
  if (refuse_void_branches (res, e, "match"))
    return error_value ();
  return Value (res.var, res.type);
}

/* ---------------------------------------------------------------------
   or blocks and propagation.  */

/* A failed result of the result type RT whose error is none, as the
   official compiler gives for absence propagated with ! or ?.  */

static tree
none_error_result (FnCtx &fc, VType *rt, location_t loc)
{
  tree gt = gcc_type (rt);
  vec<constructor_elt, va_gc> *ce = NULL;
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "state"),
			  build_int_cst (unsigned_char_type_node, 2));
  Value err = to_iface (fc, Value (null_pointer_node, bt.none), bt.ierror,
			loc);
  if (err.ok ())
    CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"), err.t);
  return build_constructor (gt, ce);
}

static Value
propagate (FnCtx &fc, tree o, VType *ot, location_t loc, bool is_result)
{
  VType *ret = fc.ret ? unalias (fc.ret) : bt.void_;
  tree fail_cond = build2 (NE_EXPR, boolean_type_node, opt_state (o),
			   build_int_cst (unsigned_char_type_node, 0));
  fc.push_stmts ();
  if (ret->kind == TK_OPTION || ret->kind == TK_RESULT)
    {
      Value r;
      if (ret->kind == TK_RESULT && is_result)
	{
	  /* Forward the error.  */
	  tree gt = gcc_type (fc.ret);
	  vec<constructor_elt, va_gc> *ce = NULL;
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "state"),
				  build_int_cst (unsigned_char_type_node, 2));
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"), res_err (o));
	  r = Value (build_constructor (gt, ce), fc.ret);
	}
      else if (ret->kind == TK_RESULT)
	/* none converted to an error.  */
	r = Value (none_error_result (fc, fc.ret, loc), fc.ret);
      else
	r = option_none (fc.ret);
      fc.add (build_return (fc, r.t));
    }
  else
    {
      /* In main (or a function without an option), panic, as the
	 official compiler does, with the error or `option not set ()`,
	 and where.  */
      tree msg = NULL_TREE;
      if (is_result)
	{
	  /* The message alone, without the code.  */
	  Value err (save_to_tmp (fc, res_err (o)), bt.ierror);
	  err.lvalue = true;
	  Value m = call_iface_method (fc, err, "msg", std::vector<Value> (),
				       loc);
	  if (m.ok ())
	    msg = m.t;
	}
      else
	msg = build_v_string ("option not set ()");
      if (msg)
	{
	  tree call = build_call_n (rt ("__v_panic_at"), 4, msg,
				    build_v_string (loc_file (loc)),
				    isize_cst (loc_line (loc)),
				    build_v_string (fn_display_name (fc)
						    + "()"));
	  SET_EXPR_LOCATION (call, loc);
	  fc.add (call);
	}
    }
  tree fail = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node, fail_cond, fail,
		  build_empty_stmt (loc)));
  if (unalias (ot->elem)->kind == TK_VOID)
    return Value (build_empty_stmt (loc), bt.void_);
  return Value (opt_data (o), ot->elem);
}

/* As with the official compiler, an or block that ends in an error, a
   value of IError, in a function that returns a result, returns that
   error, unless the block gives an interface itself.  Adds the return
   and gives true for such a value BV of a block for PAYLOAD.  */

static bool
or_error_return (FnCtx &fc, Value bv, VType *payload)
{
  if (!bv.ok () || bv.noreturn || !bv.type || unalias (bv.type) != bt.ierror
      || !payload || unalias (payload)->kind == TK_IFACE)
    return false;
  VType *ret = fc.ret ? unalias (fc.ret) : nullptr;
  if (!ret || ret->kind != TK_RESULT)
    return false;
  tree gt = gcc_type (fc.ret);
  vec<constructor_elt, va_gc> *ce = NULL;
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "state"),
			  build_int_cst (unsigned_char_type_node, 2));
  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"), bv.t);
  fc.add (build_return (fc, build_constructor (gt, ce)));
  return true;
}

/* Whether an or block whose payload is PT, where EXPECTED is expected,
   makes an option of it, as with the official compiler: where an option
   of the payload is expected, the block may give `none` or an option,
   and the expression is the option of the payload or of what the block
   gives.  */

static bool
or_makes_option (VType *&expected, VType *pt, Block *block = nullptr)
{
  /* With nothing expected, a block that gives none makes an option of
     the payload, where BLOCK is given: as with the official compiler, for
     the lookup of an element that is an option itself.  */
  if (!expected && pt && block && !block->stmts.empty ()
      && block->stmts.back ()->kind == S_EXPR && block->stmts.back ()->expr
      && strip_parens (block->stmts.back ()->expr)->kind == E_NONE
      && unalias (pt)->kind != TK_VOID && unalias (pt)->kind != TK_OPTION)
    expected = option_of (pt);
  if (!expected || !pt)
    return false;
  VType *ue = unalias (expected);
  /* So with a result of the payload expected, as by a return: the block
     may give a result, or an error, which fails it.  */
  if (ue->kind == TK_RESULT && ue->elem && unalias (pt)->kind != TK_VOID
      && unalias (ue->elem) == unalias (pt) && bt.ierror
      && unalias (pt) != unalias (bt.ierror))
    return true;
  return ue->kind == TK_OPTION && ue->elem && unalias (pt)->kind != TK_VOID
	 && unalias (ue->elem) == unalias (pt);
}

/* The option of type OT that an or block makes, from the payload PAYLOAD
   where the expression succeeds, under the condition OK_COND, and the
   value of the block BLOCK otherwise.  */

static Value
or_option_value (FnCtx &fc, Expr *e, VType *ot, tree ok_cond, Value payload,
		 tree err)
{
  tree res = fc.tmp_for (ot);
  fc.push_stmts ();
  Value pv = convert_to (fc, payload, ot, e->loc);
  if (pv.ok ())
    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, pv.t));
  tree ok = fc.pop_stmts ();
  fc.push_stmts ();
  fc.push_scope ();
  if (err)
    v_declare_err (fc, err, e->loc);
  int errors = errorcount;
  Value bv = lower_block_value (fc, e->block, ot, false);
  fc.pop_scope ();
  check_or_value (fc, e, bv, unalias (ot)->elem, false, errors);
  if (or_error_return (fc, bv, unalias (ot)->elem))
    ;
  else if (!bv.noreturn && bv.ok () && bv.type->kind != TK_VOID)
    {
      bv = convert_to (fc, bv, ot, e->loc);
      if (bv.ok ())
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, bv.t));
    }
  tree fail = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node, ok_cond, ok, fail));
  return Value (res, ot);
}

Value
lower_or (FnCtx &fc, Expr *e, VType *expected)
{
  Expr *x = e->a;
  /* Whether it is a statement, whose block needs no value.  */
  bool unused = fc.unused_value == e;
  int errors = errorcount;
  /* As with the official compiler, `match x {...} or {...}` of an option
     or a result X is `match (x or {...}) {...}`.  */
  if (x->kind == E_MATCH && e->or_kind == OR_BLOCK && x->a)
    {
      VType *st = expr_type_quiet (fc, x->a);
      if (st && (unalias (st)->kind == TK_OPTION
		 || unalias (st)->kind == TK_RESULT))
	{
	  Expr *sub = new_expr (E_OR, e->loc);
	  sub->a = x->a;
	  sub->or_kind = OR_BLOCK;
	  sub->block = e->block;
	  Expr *m = new_expr (E_MATCH, x->loc);
	  *m = *x;
	  m->a = sub;
	  return lower_match (fc, m, expected, false);
	}
    }
  /* Map/array lookups with or blocks.  */
  if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE
      && e->or_kind == OR_BLOCK)
    {
      IfBranch br;
      br.cond = x;
      br.loc = e->loc;
      Value payload;
      tree err = NULL_TREE;
      VType *pt = nullptr;
      tree cond = guard_condition (fc, br, &payload, &err, &pt);
      if (cond == error_mark_node)
	return error_value ();
      VType *ct = expr_type_quiet (fc, x->a);
      while (ct && unalias (ct)->kind == TK_PTR)
	ct = unalias (ct)->elem;
      VType *elem = !ct ? nullptr
		    : unalias (ct)->kind == TK_MAP ? unalias (ct)->elem2
		    : unalias (ct)->kind == TK_ARRAY ? unalias (ct)->elem
		    : nullptr;
      bool opt_elem = elem && unalias (elem)->kind == TK_OPTION;
      if (or_makes_option (expected, pt, opt_elem ? e->block : nullptr))
	return or_option_value (fc, e, expected, cond, payload, NULL_TREE);
      tree res = fc.tmp_for (pt);
      fc.push_stmts ();
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, payload.t));
      tree ok = fc.pop_stmts ();
      fc.push_stmts ();
      fc.push_scope ();
      errors = errorcount;
      Value bv = lower_block_value (fc, e->block, pt, false, unused);
      fc.pop_scope ();
      check_or_value (fc, e, bv, pt, unused, errors);
      if (or_error_return (fc, bv, pt))
	;
      else if (!bv.noreturn && bv.ok () && bv.type->kind != TK_VOID)
	{
	  bv = stored_value (fc, bv, pt, e->loc, "`or` block value");
	  if (bv.ok ())
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, bv.t));
	}
      tree fail = fc.pop_stmts ();
      fc.add (build3 (COND_EXPR, void_type_node, cond, ok, fail));
      return Value (res, pt);
    }
  if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE
      && e->or_kind != OR_BLOCK)
    {
      /* arr[i]! / m[k]? : propagate absence.  */
      IfBranch br;
      br.cond = x;
      Value payload;
      tree err = NULL_TREE;
      VType *pt = nullptr;
      bool map_lookup = false;
      tree cond = guard_condition (fc, br, &payload, &err, &pt, &map_lookup);
      if (cond == error_mark_node)
	return error_value ();
      fc.push_stmts ();
      VType *ret = fc.ret ? unalias (fc.ret) : bt.void_;
      if (ret->kind == TK_OPTION)
	fc.add (build_return (fc, option_none (fc.ret).t));
      else if (ret->kind == TK_RESULT && map_lookup && comp.builtin
	       && comp.builtin->fns.count ("error"))
	{
	  /* As with the official compiler, a missing key is an error of
	     its own.  */
	  FnInfo *ef = comp.builtin->fns["error"];
	  before_vinit_check_call (fc, ef, e->loc);
	  tree gt = gcc_type (fc.ret);
	  vec<constructor_elt, va_gc> *ce = NULL;
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "state"),
				  build_int_cst (unsigned_char_type_node, 2));
	  CONSTRUCTOR_APPEND_ELT (ce, find_field (gt, "err"),
				  build_call_n (get_fn_decl (ef), 1,
						build_v_string ("map key does "
								"not exist")));
	  fc.add (build_return (fc, build_constructor (gt, ce)));
	}
      else if (ret->kind == TK_RESULT)
	fc.add (build_return (fc, none_error_result (fc, fc.ret, e->loc)));
      else
	fc.add (build_panic ("index out of range", e->loc));
      tree fail = fc.pop_stmts ();
      fc.add (build3 (COND_EXPR, void_type_node,
		      build1 (TRUTH_NOT_EXPR, boolean_type_node, cond), fail,
		      build_empty_stmt (e->loc)));
      return payload;
    }
  if (x->kind == E_PREFIX && x->op == T_ARROW)
    {
      /* A channel receive: its or block, as V's documentation has it,
	 gets in `err` the error that the channel was closed with, or one
	 of its own, and ? and ! propagate it.  */
      Value chv = lower_expr (fc, x->a);
      if (!chv.ok ())
	return error_value ();
      if (unalias (chv.type)->kind != TK_CHAN)
	{
	  error_at (x->loc, "cannot receive from a value of type %qs",
		    chv.type->name.c_str ());
	  return error_value ();
	}
      tree cht = save_to_tmp (fc, chv.t);
      VType *pt = unalias (chv.type)->elem;
      tree out = fc.tmp_for (pt);
      v_mark_addressable (out);
      Value payload (out, pt);
      tree st = save_to_tmp (fc, build2 (EQ_EXPR, boolean_type_node,
					  build_call_n (rt ("__v_chan_pop"), 2,
							cht,
							build_fold_addr_expr
							  (out)),
					  integer_zero_node));
      auto close_error = [&] () -> tree {
	tree ep = save_to_tmp (fc, build_call_n (rt ("__v_chan_err"), 1, cht));
	tree ev = fc.tmp_for (bt.ierror);
	tree ipt = build_pointer_type (gcc_type (bt.ierror));
	before_vinit_check_call (fc, comp.builtin->fns["error"], e->loc);
	fc.add (build3 (COND_EXPR, void_type_node,
			build2 (NE_EXPR, boolean_type_node, ep,
				null_pointer_node),
			build2 (MODIFY_EXPR, TREE_TYPE (ev), ev,
				build_simple_mem_ref (fold_convert (ipt, ep))),
			build2 (MODIFY_EXPR, TREE_TYPE (ev), ev,
				build_call_n (get_fn_decl (comp.builtin->fns
							   ["error"]), 1,
					      build_v_string ("channel "
							      "closed")))));
	return ev;
      };
      if (e->or_kind != OR_BLOCK)
	{
	  bool is_res = e->or_kind == OR_PROPAGATE_RES;
	  VType *ot = is_res ? result_of (pt) : option_of (pt);
	  tree o = fc.tmp_for (ot);
	  fc.push_stmts ();
	  Value okv = wrap_option (fc, payload, ot, e->loc);
	  if (okv.ok ())
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (o), o, okv.t));
	  tree ok_stmts = fc.pop_stmts ();
	  fc.push_stmts ();
	  Value failv = is_res ? result_error (fc, Value (close_error (),
							  bt.ierror), ot,
					       e->loc)
			       : option_none (ot);
	  if (failv.ok ())
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (o), o, failv.t));
	  tree fail_stmts = fc.pop_stmts ();
	  fc.add (build3 (COND_EXPR, void_type_node, st, ok_stmts,
			  fail_stmts));
	  VType *ret = fc.ret ? unalias (fc.ret) : bt.void_;
	  bool in_main = (fc.fn && fc.fn->mod && fc.fn->mod->path == "main"
			  && fc.fn->name == "main" && !fc.fn->recv)
			 || fc.in_init;
	  if (!in_main && is_res && ret->kind != TK_RESULT)
	    {
	      error_at (e->loc, "to propagate the Result call, %qs must "
				"return a Result",
			fc.fn ? fc.fn->name.c_str () : "");
	      return error_value ();
	    }
	  if (!in_main && !is_res && ret->kind != TK_OPTION)
	    {
	      error_at (e->loc, "to propagate the Option call, %qs must "
				"return an Option",
			fc.fn ? fc.fn->name.c_str () : "");
	      return error_value ();
	    }
	  return propagate (fc, o, unalias (ot), e->loc, is_res);
	}
      fc.push_stmts ();
      fc.push_scope ();
      v_declare_err (fc, close_error (), e->loc);
      errors = errorcount;
      Value bv = lower_block_value (fc, e->block, pt, false, unused);
      fc.pop_scope ();
      check_or_value (fc, e, bv, pt, unused, errors);
      if (or_error_return (fc, bv, pt))
	;
      else if (!bv.noreturn && bv.ok () && bv.type->kind != TK_VOID)
	{
	  bv = stored_value (fc, bv, pt, e->loc, "`or` block value");
	  if (bv.ok ())
	    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (payload.t), payload.t,
			    bv.t));
	}
      tree fail = fc.pop_stmts ();
      fc.add (build3 (COND_EXPR, void_type_node,
		      build1 (TRUTH_NOT_EXPR, boolean_type_node, st), fail,
		      build_empty_stmt (e->loc)));
      return payload;
    }
  /* What is expected of the value gives a generic function the type
     arguments that its arguments do not.  */
  Value v = lower_expr (fc, x, generic_call_p (fc, x) ? expected : nullptr);
  if (!v.ok ())
    return v;
  VType *t = unalias (v.type);
  /* The official compiler takes `or {}`, `!` and `?` after a slice, and
     makes nothing of them: a slice out of range panics all the same.  */
  if (x->kind == E_INDEX && x->b && x->b->kind == E_RANGE
      && t->kind != TK_OPTION && t->kind != TK_RESULT)
    return v;
  /* Nor of an `or` block after `obj.$method()` of a method that returns
     neither an option nor a result, among the methods of a reflection
     loop, some of which may.  */
  if (e->or_kind == OR_BLOCK && x->kind == E_CALL && x->a
      && x->a->kind == E_COMPTIME_SELECTOR && !x->a->b
      && (x->a->name == "method"
	  || (fc.ct.count (x->a->name)
	      && fc.ct[x->a->name].kind == "method"))
      && t->kind != TK_OPTION
      && t->kind != TK_RESULT)
    return v;
  /* `x?` or `x or {}` of an option that a smart cast narrows to its value,
     after `x != none`: the value, as with the official compiler.  */
  std::string cpath;
  if (t->kind != TK_OPTION && t->kind != TK_RESULT && expr_path (x, cpath))
    if (const SmartCast *c = fc.find_cast (cpath))
      if (unalias (c->from)->kind == TK_OPTION
	  || unalias (c->from)->kind == TK_RESULT)
	return v;
  /* Nor of `!` and `?` after anything but a call of a function, as in
     `int(f()!)!', which is no error, but says what is not so.  */
  if (t->kind != TK_OPTION && t->kind != TK_RESULT && t->kind != TK_VOID
      && e->or_kind != OR_BLOCK)
    {
      Expr *y = strip_parens (x);
      VType *cast = nullptr;
      if (y->kind != E_CALL
	  || (y->args.size () == 1 && is_type_expr (fc, y->a, &cast)))
	{
	  if (!flag_v_issue_compatible && !fc.discard)
	    warning_at (e->loc, 0, "%qs has no effect on a value of type %qs",
			e->or_kind == OR_PROPAGATE_OPT ? "?" : "!",
			v.type->name.c_str ());
	  return v;
	}
    }
  if (t->kind != TK_OPTION && t->kind != TK_RESULT)
    {
      if (e->or_kind == OR_BLOCK)
	error_at (e->loc, "%<or%> block used on an expression of type %qs, "
			  "which is not an option or a result",
		  v.type->name.c_str ());
      else
	error_at (e->loc, "%qs used on an expression of type %qs, which is "
			  "not an option or a result",
		  e->or_kind == OR_PROPAGATE_OPT ? "?" : "!",
		  v.type->name.c_str ());
      return error_value ();
    }
  if (e->or_kind != OR_BLOCK)
    {
      /* As with the official V compiler, ? propagates an option and ! a
	 result, out of a function that returns the same, or out of main, or
	 a test function of a test file, which panics.  */
      std::string src = expr_to_string (x);
      if (e->or_kind == OR_PROPAGATE_OPT && t->kind == TK_RESULT)
	{
	  error_at (e->loc, "propagating a Result like an Option is "
			    "deprecated, use %<%s!%> instead of %<%s?%>",
		    src.c_str (), src.c_str ());
	  return error_value ();
	}
      if (e->or_kind == OR_PROPAGATE_RES && t->kind == TK_OPTION)
	{
	  error_at (e->loc, "to propagate a Result, the call must also "
			    "return a Result type");
	  return error_value ();
	}
      /* The official compiler does not check it in a type in a generic
	 function, `!typeof(f()! * 2)`, where nothing is evaluated.  */
      if ((fc.type_only || fc.discard) && !fc.subst.empty ())
	return Value (opt_data (save_to_tmp (fc, v.t)), t->elem);
      VType *ret = fc.ret ? unalias (fc.ret) : bt.void_;
      bool in_main = (fc.fn && fc.fn->mod && fc.fn->mod->path == "main"
		      && fc.fn->name == "main" && !fc.fn->recv)
		     || fc.in_init;
      if (flag_v_test && fc.fn && !fc.fn->recv && fc.fn->mod == comp.current
	  && (fc.fn->name.compare (0, 5, "test_") == 0
	      || fc.fn->name == "testsuite_begin"
	      || fc.fn->name == "testsuite_end"))
	in_main = true;
      /* As with the official compiler, a field of a reflection loop,
	 `obj.$(field.name)?`, propagates out of any function, panicking
	 where none is to propagate to, as out of main.  */
      if (strip_parens (x)->kind == E_COMPTIME_SELECTOR
	  && t->kind == TK_OPTION)
	in_main = true;
      /* And so does an option or a result that a local variable holds,
	 where V's documentation has the rule for calls only.  */
      if (strip_parens (x)->kind == E_IDENT
	  && fc.lookup_var (strip_parens (x)->name))
	in_main = true;
      const char *fname = fc.fn ? fc.fn->name.c_str () : "";
      if (!in_main && t->kind == TK_OPTION && ret->kind != TK_OPTION)
	{
	  error_at (e->loc, "to propagate the Option call, %qs must return "
			    "an Option", fname);
	  return error_value ();
	}
      if (!in_main && t->kind == TK_RESULT && ret->kind != TK_RESULT)
	{
	  error_at (e->loc, "to propagate the Result call, %qs must return "
			    "a Result", fname);
	  return error_value ();
	}
      /* An option is returned as it is, which the official compiler does
	 not check in generic functions.  */
      if (e == fc.return_value && t->kind == TK_OPTION && fc.subst.empty ())
	{
	  error_at (e->loc, "%<?%> is not needed, use %<return %s%>",
		    src.c_str ());
	  return error_value ();
	}
    }
  tree o = save_to_tmp (fc, v.t);
  if (!DECL_P (o))
    {
      tree t2 = fc.tmp (TREE_TYPE (o));
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (t2), t2, o));
      o = t2;
    }
  if (e->or_kind != OR_BLOCK)
    return propagate (fc, o, t, e->loc, t->kind == TK_RESULT);
  /* or { ... }  */
  VType *et = t->elem;
  if (or_makes_option (expected, et))
    return or_option_value (fc, e, expected,
			    build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				    build_int_cst (unsigned_char_type_node,
						   0)),
			    Value (opt_data (o), et),
			    t->kind == TK_RESULT ? res_err (o) : NULL_TREE);
  bool is_void = unalias (et)->kind == TK_VOID;
  tree res = is_void ? NULL_TREE : fc.tmp_for (et);
  fc.push_stmts ();
  if (res)
    fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, opt_data (o)));
  tree ok = fc.pop_stmts ();
  fc.push_stmts ();
  fc.push_scope ();
  if (t->kind == TK_RESULT)
    v_declare_err (fc, res_err (o), e->loc);
  errors = errorcount;
  Value bv = lower_block_value (fc, e->block, is_void ? nullptr : et, false,
				unused || is_void);
  fc.pop_scope ();
  check_or_value (fc, e, bv, et, unused || is_void, errors);
  if (!is_void && or_error_return (fc, bv, et))
    ;
  else if (!is_void && !bv.noreturn && bv.ok () && bv.type->kind != TK_VOID)
    {
      bv = stored_value (fc, bv, et, e->loc, "`or` block value");
      if (bv.ok ())
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, bv.t));
    }
  else if (bv.ok () && bv.t && bv.type->kind != TK_VOID)
    fc.add (bv.t);
  tree fail = fc.pop_stmts ();
  fc.add (build3 (COND_EXPR, void_type_node,
		  build2 (EQ_EXPR, boolean_type_node, opt_state (o),
			  build_int_cst (unsigned_char_type_node, 0)),
		  ok, fail));
  (void) expected;
  if (is_void)
    return Value (build_empty_stmt (e->loc), bt.void_);
  return Value (res, et);
}

/* ---------------------------------------------------------------------
   select and lock.  */

/* Lower a select.  IS_STMT is true for a select statement, whose value
   is not used: like the official compiler, a statement pops zero values
   from channels that are closed, an expression counts them as closed,
   and else runs for closed channels only in a statement.  */

Value
lower_select (FnCtx &fc, Expr *e, bool is_stmt)
{
  std::vector<SelectBranch *> ops;
  SelectBranch *timeout = nullptr;
  SelectBranch *els = nullptr;
  for (auto &br : e->selects)
    {
      if (br.is_else)
	els = &br;
      else if (br.timeout)
	timeout = &br;
      else
	ops.push_back (&br);
    }
  size_t n = ops.size ();
  tree arr_p = fc.tmp (build_array_type_nelts (ptr_type_node, n ? n : 1));
  tree arr_i = fc.tmp (build_array_type_nelts (integer_type_node,
					       n ? n : 1));
  tree arr_d = fc.tmp (build_array_type_nelts (ptr_type_node, n ? n : 1));
  v_mark_addressable (arr_p);
  v_mark_addressable (arr_i);
  v_mark_addressable (arr_d);
  struct OpInfo
  {
    tree buf;
    VType *et;
    Stmt *stmt;
    bool is_push;
  };
  std::vector<OpInfo> infos;
  for (size_t i = 0; i < n; i++)
    {
      Stmt *s = ops[i]->stmt;
      OpInfo info;
      info.stmt = s;
      info.is_push = false;
      Expr *chan_e = nullptr;
      Expr *val_e = nullptr;
      if (s->kind == S_EXPR && s->expr->kind == E_INFIX
	  && s->expr->op == T_ARROW)
	{
	  info.is_push = true;
	  chan_e = s->expr->a;
	  val_e = s->expr->b;
	}
      else
	{
	  Expr *rx = s->kind == S_EXPR ? s->expr
		     : (s->rhs.empty () ? nullptr : s->rhs[0]);
	  if (!rx || rx->kind != E_PREFIX || rx->op != T_ARROW)
	    {
	      error_at (ops[i]->loc, "invalid select branch");
	      return error_value ();
	    }
	  chan_e = rx->a;
	}
      Value ch = lower_expr (fc, chan_e);
      if (!ch.ok () || unalias (ch.type)->kind != TK_CHAN)
	{
	  error_at (ops[i]->loc, "select branches need channels");
	  return error_value ();
	}
      info.et = unalias (ch.type)->elem;
      info.buf = fc.tmp_for (info.et);
      v_mark_addressable (info.buf);
      if (info.is_push)
	{
	  Value v = lower_expr (fc, val_e, info.et);
	  v = convert_to (fc, v, info.et, val_e->loc);
	  if (!v.ok ())
	    return error_value ();
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (info.buf), info.buf, v.t));
	}
      /* 2 is a pop of values whose zero value is null, which a closed
	 channel does not give in safe code.  */
      std::string null_field;
      int op_kind = info.is_push ? 1
		    : !flag_v_issue_compatible && fc.unsafe_depth == 0
		      && null_in_zero (info.et, &null_field, true) ? 2 : 0;
      fc.add (build2 (MODIFY_EXPR, ptr_type_node,
		      build4 (ARRAY_REF, ptr_type_node, arr_p, size_int (i),
			      NULL_TREE, NULL_TREE), ch.t));
      fc.add (build2 (MODIFY_EXPR, integer_type_node,
		      build4 (ARRAY_REF, integer_type_node, arr_i,
			      size_int (i), NULL_TREE, NULL_TREE),
		      build_int_cst (integer_type_node, op_kind)));
      fc.add (build2 (MODIFY_EXPR, ptr_type_node,
		      build4 (ARRAY_REF, ptr_type_node, arr_d, size_int (i),
			      NULL_TREE, NULL_TREE),
		      build_fold_addr_expr (info.buf)));
      infos.push_back (info);
    }
  /* No time limit is INT64_MAX, else a negative timeout: see
     __v_chan_select_mode.  */
  tree tmo = build_int_cst (gcc_type (bt.i64), INTTYPE_MAXIMUM (int64_t));
  if (els)
    tmo = build_int_cst (gcc_type (bt.i64), -1);
  if (timeout)
    {
      Value t = lower_expr (fc, timeout->timeout, bt.i64);
      t = convert_to (fc, t, bt.i64, timeout->loc);
      if (t.ok ())
	tmo = t.t;
    }
  /* SELECT_READY for statements, SELECT_CLOSED for expressions.  */
  tree mode = build_int_cst (integer_type_node, is_stmt ? 1 : 0);
  tree idx = save_to_tmp (fc, build_call_n (rt ("__v_chan_select_mode"), 6,
					    isize_cst (n),
					    build_fold_addr_expr (arr_p),
					    build_fold_addr_expr (arr_i),
					    build_fold_addr_expr (arr_d),
					    tmo, mode));
  tree chainv = build_empty_stmt (e->loc);
  if (timeout || els)
    {
      SelectBranch *tb = timeout ? timeout : els;
      tree b = lower_block (fc, tb->body);
      /* In a statement, else also runs when all channels are closed.  */
      tree when = els && is_stmt
		  ? build2 (LT_EXPR, boolean_type_node, idx, isize_cst (0))
		  : build2 (EQ_EXPR, boolean_type_node, idx, isize_cst (-1));
      chainv = build3 (COND_EXPR, void_type_node, when, b, chainv);
    }
  for (size_t i = n; i-- > 0;)
    {
      fc.push_stmts ();
      fc.push_scope ();
      Stmt *s = infos[i].stmt;
      if (!infos[i].is_push)
	{
	  if (s->kind == S_DECL && !s->lhs.empty ()
	      && s->lhs[0]->kind == E_IDENT)
	    {
	      check_shadowing (fc, s->lhs[0]->name, s->lhs[0]->loc,
			       ShadowKind::select, infos[i].et);
	      v_declare_local (fc, s->lhs[0]->name, infos[i].et,
			       infos[i].buf,
			       s->lhs_mut.empty () ? false
			       : (bool) s->lhs_mut[0], s->loc);
	    }
	  else if (s->kind == S_ASSIGN && !s->lhs.empty ())
	    {
	      Value r = lower_assign_value (fc, s->lhs[0],
					    Value (infos[i].buf, infos[i].et),
					    s->loc);
	      if (r.t)
		fc.add (r.t);
	    }
	}
      fc.scopes.back ().is_block = true;
      lower_stmts (fc, ops[i]->body->stmts, 0);
      fc.pop_scope ();
      tree b = fc.pop_stmts ();
      chainv = build3 (COND_EXPR, void_type_node,
		       build2 (EQ_EXPR, boolean_type_node, idx,
			       isize_cst (i)), b, chainv);
    }
  fc.add (chainv);
  return Value (build2 (NE_EXPR, boolean_type_node, idx, isize_cst (-2)),
		bt.bool_);
}

/* The shared block pointer of a shared value expression.  */

bool
shared_block (FnCtx &fc, Expr *x, tree *blk, std::string *name,
	      VType **type)
{
  if (x->kind == E_IDENT)
    {
      LocalVar *lv = fc.lookup_var (x->name);
      if (lv && lv->is_shared)
	{
	  *blk = lv->decl;
	  *name = x->name;
	  if (type)
	    *type = lv->type;
	  return true;
	}
      extern GlobalInfo *find_global (Module *m, const std::string &n);
      if (fc.mod)
	if (GlobalInfo *g = find_global (fc.mod, x->name))
	  if (g->is_shared)
	    {
	      before_vinit_check_global (fc, g, x->loc);
	      *blk = g->var;
	      *name = x->name;
	      if (type)
		*type = g->type;
	      return true;
	    }
    }
  if (x->kind == E_SELECTOR)
    {
      /* A shared field of a shared struct is reached to be locked
	 without the struct's lock, as with the official compiler.  */
      LocalVar *slv = x->a->kind == E_IDENT ? fc.lookup_var (x->a->name)
		      : nullptr;
      Value obj = slv && slv->is_shared ? local_value (fc, slv)
		  : lower_lvalue (fc, x->a);
      if (!obj.ok ())
	return false;
      while (unalias (obj.type)->kind == TK_PTR)
	obj = deref (obj);
      if (unalias (obj.type)->kind == TK_STRUCT)
	{
	  Value f = field_access (fc, obj, x->name, x->loc, true);
	  if (f.ok () && unalias (f.type)->kind == TK_SHARED
	      && !union_read_ok (fc, f, x->loc))
	    return false;
	  if (f.ok () && unalias (f.type)->kind == TK_SHARED)
	    {
	      *blk = f.t;
	      shared_path (fc, x, *name);
	      if (type)
		*type = f.type;
	      return true;
	    }
	}
    }
  /* A shared field that a reflection loop gives, `val.$(field.name)`.  */
  if (x->kind == E_COMPTIME_SELECTOR && x->a && x->b)
    {
      Value f = lower_comptime_selector (fc, x, nullptr);
      if (f.ok () && unalias (f.type)->kind == TK_SHARED
	  && expr_path (x, *name))
	{
	  *blk = f.t;
	  if (type)
	    *type = f.type;
	  return true;
	}
      return false;
    }
  /* An element of an array of shared values.  */
  if (x->kind == E_INDEX && x->b && x->b->kind != E_RANGE)
    {
      VType *at = expr_type_quiet (fc, x->a);
      VType *au = at ? unalias (at) : nullptr;
      while (au && au->kind == TK_PTR)
	au = unalias (au->elem);
      if (au && (au->kind == TK_ARRAY || au->kind == TK_FIXED)
	  && unalias (au->elem)->kind == TK_SHARED)
	{
	  Value el = lower_shared_element (fc, x);
	  if (!el.ok ())
	    return false;
	  *blk = el.t;
	  if (!expr_path (x, *name))
	    *name = expr_to_string (x);
	  if (type)
	    *type = au->elem;
	  return true;
	}
    }
  return false;
}

/* Lower with LOWER what runs with the shared BLK, which lock blocks name
   NAME, locked for reading or writing, as an operation on a shared map
   does that locks the map by itself.  */

Value
with_shared_locked (FnCtx &fc, tree blk, const std::string &name, bool read,
		    const std::function<Value ()> &lower)
{
  blk = save_to_tmp (fc, blk);
  tree mtx = component (build_simple_mem_ref (blk), "mtx");
  fc.add (build_call_n (rt (read ? "__v_mutex_rlock" : "__v_mutex_lock"), 1,
			mtx));
  fc.push_stmts ();
  fc.push_scope ();
  tree val = component (build_simple_mem_ref (blk), "val");
  LockedShared &l = fc.scopes.back ().locked[name];
  l.ptr = save_to_tmp (fc, build_fold_addr_expr (val));
  l.read = read;
  Value v = lower ();
  tree res = NULL_TREE;
  if (v.ok () && v.t && v.type->kind != TK_VOID && !v.noreturn)
    {
      res = fc.tmp_for (v.type);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, v.t));
    }
  else if (v.ok () && v.t)
    fc.add (v.t);
  fc.pop_scope ();
  tree body = fc.pop_stmts ();
  tree unlock = build_call_n (rt (read ? "__v_mutex_runlock"
				  : "__v_mutex_unlock"), 1, mtx);
  fc.add (build2 (TRY_FINALLY_EXPR, void_type_node, body, unlock));
  if (!v.ok ())
    return v;
  if (res)
    return Value (res, v.type);
  return Value (build_empty_stmt (UNKNOWN_LOCATION), bt.void_);
}

Value
lower_lock (FnCtx &fc, Expr *e, VType *expected)
{
  struct Locked
  {
    tree blk;
    bool read;
    std::string name;
  };
  std::vector<Locked> locks;
  auto collect = [&] (std::vector<Expr *> &xs, bool read) {
    for (auto *x : xs)
      {
	tree blk;
	std::string name;
	if (!shared_block (fc, x, &blk, &name))
	  {
	    error_at (x->loc, "%qs is not a shared variable",
		      expr_to_string (x).c_str ());
	    continue;
	  }
	if (promoted_field_p (fc, x))
	  {
	    /* As with the official compiler.  */
	    error_at (x->loc, "%qs is a field of an embedded struct; lock it "
		      "as %qs", expr_to_string (x).c_str (), name.c_str ());
	    continue;
	  }
	Locked l;
	l.blk = save_to_tmp (fc, blk);
	l.read = read;
	l.name = name;
	locks.push_back (l);
      }
  };
  collect (e->args, false);
  collect (e->rargs, true);
  if (locks.size () == 1)
    fc.add (build_call_n (rt (locks[0].read ? "__v_mutex_rlock"
			      : "__v_mutex_lock"), 1,
			  component (build_simple_mem_ref (locks[0].blk),
				     "mtx")));
  tree mt = NULL_TREE, rt_ = NULL_TREE;
  if (locks.size () > 1)
    {
      /* In the order of their addresses, as the run time takes them.  */
      mt = fc.tmp (build_array_type_nelts (ptr_type_node, locks.size ()));
      rt_ = fc.tmp (build_array_type_nelts (integer_type_node,
					     locks.size ()));
      v_mark_addressable (mt);
      v_mark_addressable (rt_);
      for (size_t i = 0; i < locks.size (); i++)
	{
	  tree idx = size_int (i);
	  fc.add (build2 (MODIFY_EXPR, ptr_type_node,
			  build4 (ARRAY_REF, ptr_type_node, mt, idx,
				  NULL_TREE, NULL_TREE),
			  component (build_simple_mem_ref (locks[i].blk),
				     "mtx")));
	  fc.add (build2 (MODIFY_EXPR, integer_type_node,
			  build4 (ARRAY_REF, integer_type_node, rt_, idx,
				  NULL_TREE, NULL_TREE),
			  build_int_cst (integer_type_node, locks[i].read)));
	}
      fc.add (build_call_n (rt ("__v_mutex_lock_many"), 3,
			    isize_cst (locks.size ()),
			    build_fold_addr_expr (mt),
			    build_fold_addr_expr (rt_)));
    }
  fc.push_stmts ();
  fc.push_scope ();
  for (auto &l : locks)
    {
      tree val = component (build_simple_mem_ref (l.blk), "val");
      v_mark_addressable (l.blk);
      LockedShared &s = fc.scopes.back ().locked[l.name];
      s.ptr = save_to_tmp (fc, build_fold_addr_expr (val));
      s.read = l.read;
    }
  Value v = lower_block_value (fc, e->block, expected, false,
			       fc.unused_value == e);
  tree res = NULL_TREE;
  if (v.ok () && v.type->kind != TK_VOID && !v.noreturn)
    {
      res = fc.tmp_for (v.type);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, v.t));
    }
  fc.pop_scope ();
  tree body = fc.pop_stmts ();
  tree unlock = alloc_stmt_list ();
  if (mt)
    /* What the run time locked, once for a value that several of the
       objects share.  */
    append_to_statement_list_force
      (build_call_n (rt ("__v_mutex_unlock_many"), 3,
		     isize_cst (locks.size ()), build_fold_addr_expr (mt),
		     build_fold_addr_expr (rt_)), &unlock);
  else
    for (auto it = locks.rbegin (); it != locks.rend (); ++it)
      append_to_statement_list_force
	(build_call_n (rt (it->read ? "__v_mutex_runlock"
			   : "__v_mutex_unlock"),
		       1, component (build_simple_mem_ref (it->blk), "mtx")),
	 &unlock);
  fc.add (build2 (TRY_FINALLY_EXPR, void_type_node, body, unlock));
  if (res)
    return Value (res, v.type);
  return Value (build_empty_stmt (e->loc), bt.void_);
}

/* ---------------------------------------------------------------------
   Conversion to strings.  */

static Value
quoted (FnCtx &fc, tree s, char q)
{
  (void) fc;
  return Value (build_call_n (rt ("__v_string_quote"), 2, s,
			      build_int_cst (integer_type_node, q)),
		bt.string);
}

/* The variable that the value V to print is the name of, or null, also where
   the name stands for what it is narrowed to.  */

LocalVar *
v_printed_var (FnCtx &fc, const Value &v)
{
  Expr *x = v.src ? strip_parens (v.src) : nullptr;
  if (!x || x->kind != E_IDENT || fc.find_cast (x->name))
    return nullptr;
  return fc.lookup_var (x->name);
}

Value
to_string (FnCtx &fc, Value v, location_t loc, bool quote, int indent)
{
  if (!v.ok ())
    return v;
  v = default_literal (v);
  /* As with the official compiler, the variable of a loop over a reference
     to an array prints as the element that it refers to.  */
  if (unalias (v.type)->kind == TK_PTR && unalias (v.type)->elem)
    if (LocalVar *lv = v_printed_var (fc, v))
      if (lv->elem_ref)
	{
	  Value d = deref (v);
	  d.src = nullptr;
	  return to_string (fc, d, loc, quote, indent);
	}
  VType *t = v.type;
  VType *u = unalias (t);
  /* The official compiler takes a reference to a struct variable within it
     for circular where the variable itself prints.  */
  FnInfo *own;
  bool ref = u->kind == TK_PTR && u->elem
	     && unalias (u->elem)->kind == TK_STRUCT;
  if (flag_v_issue_compatible && v.lvalue && v.src && !fc.discard
      && (ref || u->kind == TK_STRUCT)
      && !has_custom_str (ref ? u->elem : t, &own))
    {
      tree a = save_to_tmp (fc, ref ? fold_convert (ptr_type_node, v.t)
				: str_guard_key (addr_of (fc, v), t));
      fc.add (build_call_n (rt ("__v_str_enter"), 1, a));
      Value w = v;
      w.src = nullptr;
      w = to_string (fc, w, loc, quote, indent);
      if (w.ok ())
	w.t = save_to_tmp (fc, w.t);
      fc.add (build_call_n (rt ("__v_str_leave"), 1, a));
      return w;
    }
  /* In a branch of several variants of a sum, the value prints as the
     variant that it holds, as with the official compiler.  */
  std::string vpath;
  const std::vector<int> *vset
    = u->kind == TK_SUM && v.src && expr_path (strip_parens (v.src), vpath)
      ? fc.find_variant_set (vpath) : nullptr;
  if (vset && vset->size () > 1)
    {
      const std::vector<VType *> &vs = sum_variants (u);
      tree s = v.lvalue ? v.t : save_to_tmp (fc, v.t);
      tree res = fc.tmp (gcc_type (bt.string));
      Value whole (s, t);
      whole.lvalue = v.lvalue;
      fc.push_stmts ();
      Value w = to_string (fc, whole, loc, quote, indent);
      if (!w.ok ())
	{
	  fc.pop_stmts ();
	  return w;
	}
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, w.t));
      tree sw = fc.pop_stmts ();
      for (size_t n = vset->size (); n-- > 0;)
	{
	  int i = (*vset)[n];
	  if (i < 0 || (size_t) i >= vs.size () || !vs[i])
	    continue;
	  Value pv (v_sum_payload (s, u, i), vs[i]);
	  pv.lvalue = true;
	  pv.sum_payload = v.is_mut && v.lvalue;
	  if (v.lvalue)
	    pv.held_in = tree_cons (build_int_cst (unsigned_type_node, i),
				    v_sum_tag (s), v.held_in);
	  fc.push_stmts ();
	  Value c = to_string (fc, pv, loc, quote, indent);
	  if (!c.ok ())
	    {
	      fc.pop_stmts ();
	      return c;
	    }
	  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (res), res, c.t));
	  tree body = fc.pop_stmts ();
	  sw = build3 (COND_EXPR, void_type_node,
		       build2 (EQ_EXPR, boolean_type_node, v_sum_tag (s),
			       build_int_cst (unsigned_type_node, i)),
		       body, sw);
	}
      fc.add (sw);
      return Value (res, bt.string);
    }
  FnInfo *custom = nullptr;
  if (bt.ierror && u == unalias (bt.ierror) && !has_custom_str (t, &custom))
    {
      /* Errors print as their message, and their code when it is
	 positive: `msg; code: 42`.  */
      Value o = v;
      if (!o.lvalue)
	o.t = save_to_tmp (fc, o.t);
      Value m = call_iface_method (fc, o, "msg", std::vector<Value> (), loc);
      Value c = call_iface_method (fc, o, "code", std::vector<Value> (), loc);
      if (!m.ok () || !c.ok ())
	return error_value ();
      tree ms = save_to_tmp (fc, m.t);
      tree cs = save_to_tmp (fc, fold_convert (gcc_type (bt.i64), c.t));
      tree st = gcc_type (bt.string);
      tree with_code
	= build_call_n (rt ("__v_string_concat"), 2,
			build_call_n (rt ("__v_string_concat"), 2, ms,
				      build_v_string ("; code: ")),
			build_call_n (rt ("__v_i64_str"), 1, cs));
      tree pos = fold_build2 (GT_EXPR, boolean_type_node, cs,
			      build_zero_cst (TREE_TYPE (cs)));
      return Value (fold_build3 (COND_EXPR, st, pos, with_code, ms),
		    bt.string);
    }
  if (has_custom_str (t, &custom))
    {
      bool saved = fc.implicit_call;
      fc.implicit_call = true;
      Value r = call_method_value (fc, custom, v, std::vector<Value> (),
				   loc);
      fc.implicit_call = saved;
      return r;
    }
  /* An interface that declares str() prints as it gives, as with the
     official compiler.  */
  if (iface_declares_str (u))
    {
      Value o = v;
      if (!o.lvalue)
	o.t = save_to_tmp (fc, o.t);
      return call_iface_method (fc, o, "str", std::vector<Value> (), loc);
    }
  switch (u->kind)
    {
    case TK_STRING:
      if (quote)
	return quoted (fc, v.t, '\'');
      return Value (v.t, bt.string);
    case TK_INT:
      if (u->is_rune)
	{
	  Value r (build_call_n (rt ("__v_rune_str"), 1,
				 fold_convert (unsigned_type_node, v.t)),
		   bt.string);
	  if (quote)
	    return quoted (fc, r.t, '`');
	  return r;
	}
      if (u->bits == 128)
	return Value (build_call_n (rt (u->is_signed ? "__v_i128_str"
					: "__v_u128_str"), 1,
				    v.t), bt.string);
      if (u->is_signed)
	return Value (build_call_n (rt ("__v_i64_str"), 1,
				    fold_convert (gcc_type (bt.i64), v.t)),
		      bt.string);
      return Value (build_call_n (rt ("__v_u64_str"), 1,
				  fold_convert (gcc_type (bt.u64), v.t)),
		    bt.string);
    case TK_FLOAT:
      if (u->bits == 32)
	return Value (build_call_n (rt ("__v_f32_str"), 1, v.t), bt.string);
      return Value (build_call_n (rt ("__v_f64_str"), 1, v.t), bt.string);
    case TK_BOOL:
      return Value (build_call_n (rt ("__v_bool_str"), 1, v.t), bt.string);
    case TK_VOIDPTR:
    case TK_NIL:
      return Value (build_call_n (rt ("__v_ptr_str"), 1,
				  fold_convert (ptr_type_node, v.t)),
		    bt.string);
    case TK_FN:
      /* As the official compiler: the function's type.  */
      return Value (build_v_string (u->name), bt.string);
    case TK_THREAD:
      return Value (build_v_string ("thread("
				    + (u->elem && unalias (u->elem)->kind
						  != TK_VOID
				       ? u->elem->name : std::string ("void"))
				    + ")"), bt.string);
    case TK_CHAN:
      {
	/* chan int{
	       cap: 0, closed: false
	   }  */
	tree ch = save_to_tmp (fc, v.t);
	std::string in0 (4 * indent, ' '), in1 (4 * (indent + 1), ' ');
	tree s = build_v_string (u->name + "{\n" + in1 + "cap: ");
	tree cap = build_call_n (rt ("__v_i64_str"), 1,
				 fold_convert (gcc_type (bt.i64),
					       build_call_n (rt ("__v_chan_cap"),
							     1, ch)));
	tree closed = build_call_n (rt ("__v_bool_str"), 1,
				    build_call_n (rt ("__v_chan_closed"), 1,
						  ch));
	auto cat = [] (tree a, tree b) {
	  return build_call_n (rt ("__v_string_concat"), 2, a, b);
	};
	s = cat (cat (cat (cat (s, cap), build_v_string (", closed: ")),
		      closed), build_v_string ("\n" + in0 + "}"));
	return Value (s, bt.string);
      }
    case TK_NONE:
      return Value (build_v_string ("none"), bt.string);
    case TK_VOID:
      error_at (loc, "cannot print a value of type %<void%>");
      return error_value ();
    case TK_PTR:
      {
	/* As the official compiler: a reference to an aggregate prints as
	   `&` and the value, at any depth; one to an enum as the value;
	   one to a string or enum further down as `&&` and the value; and
	   other references as their address, without 0x.  */
	VType *e = unalias (u->elem);
	VType *base = e;
	int depth = 1;
	while (base->kind == TK_PTR)
	  {
	    base = unalias (base->elem);
	    depth++;
	  }
	bool aggregate = base->kind == TK_STRUCT || base->kind == TK_ARRAY
			 || base->kind == TK_MAP || base->kind == TK_SUM
			 || base->kind == TK_FIXED;
	bool deeper = depth > 1 && (base->kind == TK_STRING
				    || base->kind == TK_ENUM);
	if (aggregate && depth == 1 && u->elem != e)
	  {
	    /* As the official compiler, a reference to an alias shows as
	       the alias's value, without `&`.  */
	    tree p = save_to_tmp (fc, v.t);
	    Value d (build_simple_mem_ref (p), u->elem);
	    d.lvalue = true;
	    tree res = fc.tmp (gcc_string_type ());
	    fc.push_stmts ();
	    Value s = to_string (fc, d, loc, quote, indent);
	    if (s.ok ())
	      fc.add (build2 (MODIFY_EXPR, gcc_string_type (), res, s.t));
	    tree some = fc.pop_stmts ();
	    if (!s.ok ())
	      return s;
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node, p,
				    null_pointer_node),
			    build2 (MODIFY_EXPR, gcc_string_type (), res,
				    build_v_string ("&nil")),
			    some));
	    return Value (res, bt.string);
	  }
	/* As the official compiler: a `mut n &int` parameter is its value,
	   as it is auto-dereferenced.  */
	if (depth == 1 && v.mut_ref && v.lvalue
	    && (is_numeric (e) || e->kind == TK_BOOL))
	  return to_string (fc, deref (v), loc, quote, indent);
	if (depth == 1 && e->kind == TK_OPTION)
	  {
	    /* As the official compiler: `&` and the option, &Option(42),
	       or &Option(&nil) for none.  */
	    tree p = save_to_tmp (fc, v.t);
	    Value d (build_simple_mem_ref (p), u->elem);
	    d.lvalue = true;
	    tree res = fc.tmp (gcc_string_type ());
	    fc.push_stmts ();
	    Value s = to_string (fc, d, loc, quote, indent);
	    if (s.ok ())
	      fc.add (build2 (MODIFY_EXPR, gcc_string_type (), res,
			      build_call_n (rt ("__v_string_concat"), 2,
					    build_v_string ("&"), s.t)));
	    tree some = fc.pop_stmts ();
	    if (!s.ok ())
	      return s;
	    tree none = build2 (MODIFY_EXPR, gcc_string_type (), res,
				build_v_string ("&Option(&nil)"));
	    tree st = opt_state (build_simple_mem_ref (p));
	    tree present = build3 (COND_EXPR, void_type_node,
				   build2 (EQ_EXPR, boolean_type_node, st,
					   build_zero_cst (TREE_TYPE (st))),
				   some, none);
	    fc.add (build3 (COND_EXPR, void_type_node,
			    build2 (EQ_EXPR, boolean_type_node, p,
				    null_pointer_node),
			    build2 (MODIFY_EXPR, gcc_string_type (), res,
				    build_v_string ("&nil")),
			    present));
	    return Value (res, bt.string);
	  }
	/* As the official compiler: a reference to a function, as `&foo`,
	   is the function's type.  */
	if (depth == 1 && e->kind == TK_FN)
	  return Value (build_v_string (u->elem->name), bt.string);
	if (depth == 1 && e->kind == TK_IFACE && u->elem == e)
	  {
	    /* As the official compiler: `&` and the interface value with
	       its name, &Nested(x), also where it declares str().  */
	    tree p = save_to_tmp (fc, v.t);
	    tree s = build_call_n (str_fn_decl (e), 2,
				   build_simple_mem_ref (p),
				   build_int_cst (integer_type_node, indent));
	    return Value (build3 (COND_EXPR, gcc_string_type (),
				  build2 (EQ_EXPR, boolean_type_node, p,
					  null_pointer_node),
				  build_v_string ("&nil"),
				  build_call_n (rt ("__v_string_concat"), 2,
						build_v_string ("&"), s)),
			  bt.string);
	  }
	if (base->kind == TK_IFACE)
	  aggregate = true;
	if (aggregate || deeper)
	  {
	    tree fn = str_fn_decl (t);
	    return Value (build_call_n (fn, 2, v.t,
					build_int_cst (integer_type_node,
						       indent)), bt.string);
	  }
	/* An enum, or another value with a str() of its own, which it
	   prints after `&`, as with the official compiler.  */
	FnInfo *custom;
	if (e->kind == TK_ENUM
	    || (depth == 1 && has_custom_str (u->elem, &custom)))
	  {
	    tree p = save_to_tmp (fc, v.t);
	    Value d (build_simple_mem_ref (p), u->elem);
	    d.lvalue = true;
	    Value s = to_string (fc, d, loc, quote, indent);
	    if (!s.ok ())
	      return s;
	    if (has_custom_str (u->elem, &custom))
	      s.t = build_call_n (rt ("__v_string_concat"), 2,
				  build_v_string ("&"), s.t);
	    return Value (build3 (COND_EXPR, gcc_string_type (),
				  build2 (EQ_EXPR, boolean_type_node, p,
					  null_pointer_node),
				  build_call_n (rt ("__v_ptr_hex"), 1,
						fold_convert (ptr_type_node,
							      p)),
				  s.t), bt.string);
	  }
	return Value (build_call_n (rt ("__v_ptr_hex"), 1,
				    fold_convert (ptr_type_node, v.t)),
		      bt.string);
      }
    case TK_ENUM:
      return Value (build_call_n (enum_name_fn (u), 1, v.t), bt.string);
    default:
      {
	tree fn = str_fn_decl (t);
	if (!fn)
	  {
	    error_at (loc, "cannot convert %qs to a string",
		      t->name.c_str ());
	    return error_value ();
	  }
	return Value (build_call_n (fn, 2, v.t,
				    build_int_cst (integer_type_node, indent)),
		      bt.string);
      }
    }
}

/* Whether T is an interface that declares `str() string`.  */

bool
iface_declares_str (VType *t)
{
  VType *u = unalias (t);
  if (u->kind != TK_IFACE || (bt.ierror && u == unalias (bt.ierror)))
    return false;
  resolve_iface (u);
  /* But for an @[unsafe] one, which formatting skips, as V's
     documentation has it.  */
  for (auto &m : u->iface->methods)
    if (m.name == "str" && m.params.empty () && m.ret
	&& unalias (m.ret) == unalias (bt.string) && !m.is_unsafe)
      return true;
  return false;
}

/* ---------------------------------------------------------------------
   String interpolation.  */

struct FmtSpec
{
  bool left = false, zero = false, plus = false;
  Expr *width_expr = nullptr;
  long long width = -1;
  Expr *prec_expr = nullptr;
  long long prec = -1;
  char type = 0;
};

static bool
parse_fmt (const std::string &s, FmtSpec &f, location_t loc)
{
  size_t i = 0;
  while (i < s.size () && (s[i] == '-' || s[i] == '0' || s[i] == '+'))
    {
      if (s[i] == '-')
	f.left = true;
      else if (s[i] == '0')
	f.zero = true;
      else
	f.plus = true;
      i++;
    }
  auto read_num = [&] (long long &out, Expr *&ex) {
    if (i < s.size () && s[i] == '(')
      {
	size_t j = i + 1;
	int depth = 1;
	while (j < s.size () && depth > 0)
	  {
	    if (s[j] == '(')
	      depth++;
	    else if (s[j] == ')')
	      depth--;
	    j++;
	  }
	ex = parse_expr_string (s.substr (i + 1, j - i - 2), loc);
	i = j;
	return;
      }
    if (i < s.size () && ISDIGIT (s[i]))
      {
	out = 0;
	while (i < s.size () && ISDIGIT (s[i]))
	  out = out * 10 + (s[i++] - '0');
      }
  };
  read_num (f.width, f.width_expr);
  if (i < s.size () && s[i] == '.')
    {
      i++;
      f.prec = 0;
      read_num (f.prec, f.prec_expr);
    }
  if (i < s.size ())
    f.type = s[i++];
  if (i != s.size ())
    {
      error_at (loc, "invalid format specifier %qs", s.c_str ());
      return false;
    }
  return true;
}

static tree
fmt_flags (const FmtSpec &f)
{
  return build_int_cst (integer_type_node,
			(f.left ? 1 : 0) | (f.zero ? 2 : 0) | (f.plus ? 4 : 0));
}

/* The error, as with the official compiler, for a precision given to a
   format of what is no float.  */

static Value
precision_error (location_t loc)
{
  error_at (loc, "precision specification only valid for "
	    "floating-point types");
  return error_value ();
}

static Value
format_value (FnCtx &fc, Value v, const std::string &spec, location_t loc)
{
  FmtSpec f;
  if (!parse_fmt (spec, f, loc))
    return error_value ();
  tree width = isize_cst (f.width);
  tree prec = isize_cst (f.prec);
  tree flags = fmt_flags (f);
  if (f.width_expr)
    {
      Value w = convert_to (fc, lower_expr (fc, f.width_expr, bt.int_),
			    bt.int_, loc);
      if (w.ok ())
	{
	  /* As with the official compiler, a width below zero aligns
	     to the left.  */
	  tree wt = save_to_tmp (fc, w.t);
	  tree neg = build2 (LT_EXPR, boolean_type_node, wt,
			     build_zero_cst (TREE_TYPE (wt)));
	  width = build1 (ABS_EXPR, TREE_TYPE (wt), wt);
	  flags = build2 (BIT_IOR_EXPR, integer_type_node, flags,
			  build3 (COND_EXPR, integer_type_node, neg,
				  integer_one_node, integer_zero_node));
	}
    }
  if (f.prec_expr)
    {
      Value p = convert_to (fc, lower_expr (fc, f.prec_expr, bt.int_),
			    bt.int_, loc);
      if (p.ok ())
	prec = p.t;
    }
  v = default_literal (v);
  VType *u = unalias (v.type);
  /* As with the official compiler, the letter of a format has to suit
     the type of what it formats, or of what a reference refers to, and
     only floats take a precision with one.  An option takes only a
     width, but in a compile-time loop over fields (see below).  */
  if (f.type && !(u->kind == TK_OPTION && !fc.ct.empty ()))
    {
      char c = f.type;
      VType *cu = u;
      if (cu->kind == TK_PTR && c != 'p' && cu->elem)
	cu = unalias (cu->elem);
      if (!strchr ("duxXobcsSeEfFgGrRp", c))
	{
	  error_at (loc, "unknown format specifier %<%c%>", c);
	  return error_value ();
	}
      if ((f.prec >= 0 || f.prec_expr) && cu->kind != TK_FLOAT)
	return precision_error (loc);
      bool str = c == 's' || c == 'S';
      bool ptr = u->kind == TK_PTR || u->kind == TK_VOIDPTR;
      bool chr = cu->kind == TK_INT && cu == unalias (bt.char_);
      bool ok;
      if (c == 'p' && (ptr || (v.mut_ref && v.lvalue)))
	ok = true;
      else if (v.type->kind == TK_VOIDPTR && (c == 'x' || c == 'X'))
	ok = true;
      else if (str && (ptr || v.type->kind == TK_ALIAS))
	ok = true;
      else if (cu->kind == TK_STRING)
	ok = strchr ("sSrR", c);
      else if (cu->kind == TK_FLOAT)
	ok = strchr ("eEfFgG", c);
      else if (cu->kind == TK_INT && !chr)
	ok = strchr (!cu->is_signed && !cu->is_rune ? "uxXobc" : "dxXobc", c);
      /* The values of a compile-time loop over an enum take the letters of
	 their numbers too.  */
      else if (cu->kind == TK_ENUM && !fc.ct.empty () && !str)
	ok = strchr ("dxXobc", c);
      else
	ok = str && cu->kind != TK_VOID && !chr;
      if (!ok)
	{
	  error_at (loc, "illegal format specifier %<%c%> for type %qs", c,
		    v.type->name.c_str ());
	  return error_value ();
	}
    }
  /* As with the official compiler, a numeric format of a reference to a
     number, or one with no type, formats the number: `${ref:x}`,
     `${ref:5}`.  */
  if (u->kind == TK_PTR && is_numeric (unalias (u->elem))
      && (!f.type || strchr ("xXobducfFeEgG", f.type)))
    {
      v = deref (v);
      u = unalias (v.type);
    }
  /* And `s` of a reference formats what it refers to, after `&`, or
     within a width without it: `&hi`, `[    hi]`.  */
  else if ((f.type == 's' || f.type == 'S') && u->kind == TK_PTR && u->elem
	   && unalias (u->elem)->kind != TK_VOID)
    {
      v = deref (v);
      u = unalias (v.type);
      if (f.width < 0 && !f.width_expr)
	{
	  Value inner = to_string (fc, v, loc);
	  if (!inner.ok ())
	    return inner;
	  return Value (build_call_n (rt ("__v_string_concat"), 2,
				      build_v_string ("&"), inner.t),
			bt.string);
	}
    }
  /* As with the official compiler, a format of an option formats its
     payload, or the zero value for none.  It takes only a width and
     flags, but in a compile-time loop over fields, where it may have a
     type and a precision too.  */
  if (u->kind == TK_OPTION && u->elem && unalias (u->elem)->kind != TK_VOID
      && f.type != 's')
    {
      if (fc.ct.empty () && (f.type || f.prec >= 0 || f.prec_expr))
	{
	  if (f.prec >= 0 || f.prec_expr)
	    return precision_error (loc);
	  error_at (loc, "illegal format specifier %<%c%> for type %qs",
		    f.type, v.type->name.c_str ());
	  return error_value ();
	}
      tree o = save_to_tmp (fc, v.t);
      VType *pt = u->elem;
      tree pv = build3 (COND_EXPR, gcc_type (pt),
			build2 (EQ_EXPR, boolean_type_node, opt_state (o),
				build_int_cst (TREE_TYPE (opt_state (o)), 0)),
			opt_data (o), zero_val (pt).t);
      v = Value (pv, pt);
      u = unalias (pt);
    }
  if (f.type == 'r' || f.type == 'R')
    {
      Value s = to_string (fc, v, loc);
      if (!s.ok ())
	return s;
      tree r = build_call_n (rt ("__v_string_repeat"), 2, s.t,
			     f.width < 0 ? isize_cst (1) : width);
      if (f.type == 'R')
	r = build_call_n (rt ("__v_string_to_upper"), 1, r);
      return Value (r, bt.string);
    }
  if (u->kind == TK_FLOAT || (u->kind == TK_INT && (f.type == 'f'
						    || f.type == 'F'
						    || f.type == 'e'
						    || f.type == 'E'
						    || f.type == 'g'
						    || f.type == 'G')))
    {
      return Value (build_call_n (rt ("__v_fmt_float"), 6,
				  fold_convert (double_type_node, v.t),
				  build_int_cst (integer_type_node, f.type),
				  prec, width, flags,
				  build_int_cst (integer_type_node,
						 u->kind == TK_FLOAT
						 && u->bits == 32)),
		    bt.string);
    }
  /* A rune with no type or a `d` is its character, but with a sign or
     with zeros to pad it, as with the official compiler.  */
  if ((u->kind == TK_INT
       && !(u->is_rune && (f.type == 0 || f.type == 'd') && !f.plus
	    && !(f.zero && (f.width > 0 || f.width_expr))))
      || u->kind == TK_ENUM || (u->kind == TK_BOOL && f.type == 'd'))
    {
      if (u->kind == TK_ENUM && (f.type == 0 || f.type == 's'))
	goto as_string;
      /* The official compiler forgets the rest of a format of digits of
	 another base that has a sign.  */
      if (flag_v_issue_compatible && f.plus
	  && (f.type == 'x' || f.type == 'X' || f.type == 'o'
	      || f.type == 'b'))
	return to_string (fc, v, loc);
      int base = 10;
      int upper = 0;
      switch (f.type)
	{
	case 'x': base = 16; break;
	case 'X': base = 16; upper = 1; break;
	case 'o': base = 8; break;
	case 'b': base = 2; break;
	case 'c':
	  return Value (build_call_n (rt ("__v_fmt_rune"), 3,
				      fold_convert (unsigned_type_node, v.t),
				      width, flags), bt.string);
	default: break;
	}
      bool sgn = u->kind == TK_INT ? u->is_signed : true;
      /* As with the official compiler, a 128-bit integer in another base
	 than ten is its bit pattern.  */
      if (u->kind == TK_INT && u->bits == 128)
	return Value (build_call_n (rt ("__v_fmt_int128"), 6,
				    fold_convert (gcc_type (bt.u128), v.t),
				    build_int_cst (integer_type_node,
						   sgn && base == 10),
				    build_int_cst (integer_type_node, base),
				    build_int_cst (integer_type_node, upper),
				    width, flags), bt.string);
      return Value (build_call_n (rt ("__v_fmt_int"), 6,
				  fold_convert (gcc_type (bt.i64), v.t),
				  build_int_cst (integer_type_node, sgn),
				  build_int_cst (integer_type_node, base),
				  build_int_cst (integer_type_node, upper),
				  width, flags), bt.string);
    }
as_string:
  /* As with the official compiler, a voidptr, or with `p` any reference,
     is its address in hex without 0x, as in an interpolation without a
     format.  */
  Value s;
  if (u->kind == TK_VOIDPTR || (f.type == 'p' && u->kind == TK_PTR))
    s = Value (build_call_n (rt ("__v_ptr_hex"), 1,
			     fold_convert (ptr_type_node, v.t)), bt.string);
  /* `${f:p}` of a mut parameter or receiver, which is the reference to
     the caller's value: its address.  */
  else if (f.type == 'p' && v.mut_ref && v.lvalue)
    s = Value (build_call_n (rt ("__v_ptr_hex"), 1,
			     fold_convert (ptr_type_node, addr_of (fc, v))),
	       bt.string);
  else
    s = to_string (fc, v, loc);
  if (!s.ok ())
    return s;
  if (f.width < 0 && !f.width_expr)
    return s;
  /* As with the official compiler, a string takes the columns that
     utf8_str_visible_length counts: a combining mark none.  */
  if (u->kind == TK_STRING && comp.builtin
      && comp.builtin->fns.count ("utf8_str_visible_length"))
    {
      FnInfo *vl = comp.builtin->fns["utf8_str_visible_length"];
      before_vinit_check_call (fc, vl, loc);
      tree st = save_to_tmp (fc, s.t);
      return Value (build_call_n (rt ("__v_fmt_str_cols"), 4, st, width,
				  flags,
				  fold_convert (v_int_type (),
						build_call_n (get_fn_decl (vl),
							      1, st))),
		    bt.string);
    }
  return Value (build_call_n (rt ("__v_fmt_str"), 3, s.t, width,
			      flags), bt.string);
}

Value
lower_string_interp (FnCtx &fc, Expr *e)
{
  std::vector<tree> parts;
  for (size_t i = 0; i < e->names.size (); i++)
    {
      if (!e->names[i].empty ())
	parts.push_back (build_v_string (e->names[i]));
      if (i < e->args.size ())
	{
	  if (refuse_unlocked_read (fc, e->args[i], "used as non-mut "
				    "interpolation object"))
	    return error_value ();
	  /* The official compiler finds no value in a constant of C alone,
	     or in arithmetic on one.  */
	  if (flag_v_issue_compatible)
	    {
	      std::function<bool (Expr *)> c_const = [&] (Expr *x) {
		x = strip_parens (x);
		if (x->kind == E_INFIX)
		  return c_const (x->a) || c_const (x->b);
		/* It knows the types of these.  */
		static const std::set<std::string> known
		  = { "errno", "EINTR", "EINVAL", "STDOUT_FILENO",
		      "STDERR_FILENO", "SOMAXCONN" };
		return x->kind == E_SELECTOR && x->a->kind == E_IDENT
		       && x->a->name == "C" && !fc.lookup_var ("C")
		       && !known.count (x->name);
	      };
	      if (c_const (e->args[i]))
		{
		  error_at (e->args[i]->loc, "expression does not return a "
			    "value");
		  return error_value ();
		}
	    }
	  Value v = lower_print_operand (fc, e->args[i]);
	  if (!v.ok ())
	    return error_value ();
	  if (unalias (v.type) == unalias (bt.char_) && fc.subst.empty ())
	    {
	      error_at (e->args[i]->loc, "expression returning type %<char%> "
			"cannot be used in string interpolation directly, "
			"print its address or cast it to an integer instead");
	      return error_value ();
	    }
	  std::string fmt = i < e->fmts.size () ? e->fmts[i] : std::string ();
	  /* `${x:_}` formats as `${x}` in generic functions, as with the
	     official compiler.  */
	  if (fmt == "_" && !fc.subst.empty ())
	    fmt.clear ();
	  /* As the official compiler, a voidptr interpolates as its
	     address without 0x.  */
	  Value s = fmt.empty () && unalias (v.type)->kind == TK_VOIDPTR
		    ? Value (build_call_n (rt ("__v_ptr_hex"), 1,
					   fold_convert (ptr_type_node, v.t)),
			     bt.string)
		    : fmt.empty () ? to_string (fc, v, e->args[i]->loc)
		    : format_value (fc, v, fmt, e->args[i]->loc);
	  if (!s.ok ())
	    return error_value ();
	  /* A struct that a smart cast narrows from an interface, which is a
	     reference to what it holds, interpolates after `&`, as with the
	     official compiler.  */
	  if ((fmt.empty () || fmt == "s")
	      && unalias (v.type)->kind == TK_STRUCT
	      && iface_narrowed_p (fc, e->args[i]))
	    s = Value (build_call_n (rt ("__v_string_concat"), 2,
				     build_v_string ("&"), s.t),
		       bt.string);
	  /* As with the official compiler, the parts are evaluated in
	     order.  */
	  parts.push_back (TREE_SIDE_EFFECTS (s.t) && !fc.discard
			   ? save_to_tmp (fc, s.t) : s.t);
	}
    }
  if (parts.empty ())
    return Value (build_v_string (""), bt.string);
  if (parts.size () == 1)
    return Value (parts[0], bt.string);
  if (parts.size () == 2)
    return Value (build_call_n (rt ("__v_string_concat"), 2, parts[0],
				parts[1]), bt.string);
  tree st = gcc_string_type ();
  tree arr = fc.tmp (build_array_type_nelts (st, parts.size ()));
  v_mark_addressable (arr);
  for (size_t i = 0; i < parts.size (); i++)
    fc.add (build2 (MODIFY_EXPR, st,
		    build4 (ARRAY_REF, st, arr, size_int (i), NULL_TREE,
			    NULL_TREE), parts[i]));
  return Value (build_call_n (rt ("__v_string_concat_n"), 2,
			      isize_cst (parts.size ()),
			      build_fold_addr_expr (arr)), bt.string);
}

/* ---------------------------------------------------------------------
   Struct literals.  */

/* A new shared block of the type SH, holding VAL.  */

tree
new_shared_block (FnCtx &fc, VType *sh, tree val)
{
  tree pt = gcc_type (sh);
  tree blk_t = TREE_TYPE (pt);
  tree p = fc.tmp (pt);
  fc.add (build2 (MODIFY_EXPR, pt, p,
		  fold_convert (pt, build_alloc (TYPE_SIZE_UNIT (blk_t)))));
  tree mf = TYPE_FIELDS (blk_t);
  tree vf = DECL_CHAIN (mf);
  tree blk = build_simple_mem_ref (p);
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (mf),
		  build3 (COMPONENT_REF, TREE_TYPE (mf), blk, mf, NULL_TREE),
		  build_call_n (rt ("__v_mutex_new"), 0)));
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (vf),
		  build3 (COMPONENT_REF, TREE_TYPE (vf), blk, vf, NULL_TREE),
		  val));
  return p;
}

/* Whether the V default of T is more than its zero value: a struct
   whose fields have defaults or start out as maps or channels of their
   own, or with a lock if shared, also as the elements of fixed arrays and as the first variant of
   a sum, which the official compiler gives these defaults.  */

bool
type_has_defaults (VType *t, int depth)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || is_error (u) || depth > 16)
    return false;
  switch (u->kind)
    {
    case TK_FIXED:
      {
	/* Elements that are channels and maps of their own too.  */
	VType *eu = u->elem ? unalias (u->elem) : nullptr;
	return u->len > 0
	       && (type_has_defaults (u->elem, depth + 1)
		   || (eu && (eu->kind == TK_CHAN || eu->kind == TK_MAP)));
      }
    case TK_SUM:
      {
	const std::vector<VType *> &vs = sum_variants (u);
	const std::vector<std::string> &vn = sum_variant_names (u);
	if (vs.empty () || !vs[0]
	    || (!vn.empty () && !vn[0].empty () && vn[0] != vs[0]->name))
	  return false;
	return type_has_defaults (vs[0], depth + 1);
      }
    case TK_STRUCT:
      if (u->is_c)
	return false;
      resolve_struct (u);
      if (!u->st)
	return false;
      for (auto &f : u->st->fields)
	{
	  VType *ft = f.type ? unalias (f.type) : nullptr;
	  if (f.def
	      || (ft && (ft->kind == TK_MAP || ft->kind == TK_CHAN
			 || ft->kind == TK_SHARED))
	      || type_has_defaults (f.type, depth + 1))
	    return true;
	}
      return false;
    default:
      return false;
    }
}

/* The V default of T: what `T{}' gives for a struct, a fixed array or a
   sum, the zero value for the other types.  */

Value
default_value (FnCtx &fc, VType *t, location_t loc)
{
  VType *u = unalias (t);
  if ((u->kind == TK_STRUCT && !u->is_c) || u->kind == TK_FIXED
      || (u->kind == TK_SUM && type_has_defaults (u)))
    {
      Expr fake;
      fake.kind = E_STRUCT_INIT;
      fake.loc = loc;
      bool saved = fc.implicit_zero;
      fc.implicit_zero = true;
      Value v = lower_struct_init (fc, &fake, t);
      fc.implicit_zero = saved;
      return v;
    }
  return zero_val (t);
}

/* A channel or a map of its own, of type T: what fields and elements of
   arrays of such types start out as, as with the official compiler.  */

static Value
own_container (VType *t)
{
  VType *u = unalias (t);
  if (u->kind == TK_CHAN && u->elem)
    return Value (build_call_n (rt ("__v_chan_new"), 2,
				elem_size_tree (u->elem), isize_cst (0)),
		  t);
  if (u->kind == TK_MAP && u->elem && u->elem2)
    return Value (build_call_n (rt ("__v_map_new"), 3,
				elem_size_tree (u->elem),
				elem_size_tree (u->elem2),
				build_int_cst (integer_type_node,
					       unalias (u->elem)->kind
					       == TK_STRING)),
		  t);
  return Value ();
}

/* The default of an element of an array of ET that has no `init:`: a
   channel or a map of its own, or the default of a struct, a fixed array
   or a sum.  */

static Value
element_default (FnCtx &fc, VType *et, location_t loc)
{
  VType *u = unalias (et);
  if (u->kind == TK_CHAN || u->kind == TK_MAP)
    return own_container (et);
  if (u->kind == TK_STRUCT || u->kind == TK_FIXED || u->kind == TK_SUM)
    return default_value (fc, et, loc);
  return zero_val (et);
}

static Value
lower_field_default (FnCtx &fc, const FieldInfo &f, VType *owner)
{
  if (f.def)
    {
      /* A default that is a literal of the struct without the field needs
	 itself, forever.  */
      static std::set<Expr *> active;
      struct Active
      {
	Expr *e;
	bool first;
	Active (Expr *x) : e (x), first (active.insert (x).second) {}
	~Active () { if (first) active.erase (e); }
      } now (f.def);
      if (!now.first)
	{
	  error_at (f.loc, "the default value of field %qs needs itself",
		    f.name.c_str ());
	  return error_value ();
	}
      /* Defaults are written in the declaring module.  */
      Module *sm = fc.mod;
      FileUnit *sf = fc.file;
      std::map<std::string, VType *> ss = fc.subst;
      if (owner->decl)
	{
	  fc.mod = owner->decl->mod ? owner->decl->mod : fc.mod;
	  fc.file = owner->decl->file ? owner->decl->file : fc.file;
	}
      if (owner->st && !owner->st->subst.empty ())
	fc.subst = owner->st->subst;
      Value v = lower_expr (fc, f.def, f.type);
      v = convert_to (fc, v, f.type, f.loc, "field default");
      fc.mod = sm;
      fc.file = sf;
      fc.subst = ss;
      return v;
    }
  VType *ft = unalias (f.type);
  /* The elements of a fixed array of structs too.  */
  VType *base = ft;
  while (base->kind == TK_FIXED)
    base = unalias (base->elem);
  if (base->kind == TK_STRUCT && !base->is_c)
    {
      /* Nested struct: its own defaults apply.  */
      Expr fake;
      fake.kind = E_STRUCT_INIT;
      fake.loc = f.loc;
      return lower_struct_init (fc, &fake, f.type);
    }
  /* A sum starts out as the default of its first variant, and a fixed
     array of channels or maps with ones of their own.  */
  if ((ft->kind == TK_SUM || ft->kind == TK_FIXED) && type_has_defaults (ft))
    return default_value (fc, f.type, f.loc);
  /* As with the official compiler, a channel field starts out as a
     channel of its own, which has no buffer, like the arrays and maps
     that fields start out with.  A map field starts out as an empty map
     of its own, as V's documentation has it, which copies of the struct
     share.  */
  if (ft->kind == TK_CHAN || ft->kind == TK_MAP)
    {
      Value v = own_container (f.type);
      if (v.ok ())
	return v;
    }
  return zero_val (f.type);
}

/* The field named N of S, a struct value of the type ST, or of a struct
   that it embeds, as a place, whose type it sets *FT to; null if none.  */

static tree
promoted_place (tree s, VType *st, const std::string &n, VType **ft)
{
  resolve_struct (st);
  for (auto &g : st->st->fields)
    if (g.name == n)
      {
	*ft = g.type;
	return build3 (COMPONENT_REF, TREE_TYPE (g.field), s, g.field,
		       NULL_TREE);
      }
  for (auto &g : st->st->fields)
    if (g.is_embed && unalias (g.type)->kind == TK_STRUCT)
      {
	tree sub = build3 (COMPONENT_REF, TREE_TYPE (g.field), s, g.field,
			   NULL_TREE);
	if (tree r = promoted_place (sub, unalias (g.type), n, ft))
	  return r;
      }
  return NULL_TREE;
}

/* Whether values of type T have the storage of an interface in them.  */

static bool
holds_interface (VType *t, int depth = 0)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || depth > 8)
    return false;
  if (u->kind == TK_OPTION || u->kind == TK_FIXED)
    return holds_interface (u->elem, depth + 1);
  if (u->kind == TK_STRUCT && u->st)
    {
      resolve_struct (u);
      for (auto &fi : u->st->fields)
	if (holds_interface (fi.type, depth + 1))
	  return true;
    }
  return u->kind == TK_IFACE;
}

VType *
anon_struct_of (const std::vector<std::pair<std::string, VType *> > &fields,
		bool is_union)
{
  static std::map<std::string, VType *> known;
  std::string key = is_union ? "union;" : "";
  for (auto &f : fields)
    key += f.first + ":" + type_identity (f.second) + ";";
  VType *&t = known[key];
  if (t)
    return t;
  t = new VType ();
  t->kind = TK_STRUCT;
  t->name = is_union ? "union" : "struct";
  /* A name that is the same in each module, as the linker merges what is
     generated for types by their names.  */
  t->cname = "_VAnonLit_" + symbol_hash (key).substr (2);
  t->ident = "lit";
  t->st = new StructInfo ();
  t->st->is_union = is_union;
  t->st->resolved = true;
  for (auto &f : fields)
    {
      FieldInfo fi;
      fi.name = f.first;
      fi.type = f.second;
      fi.is_pub = fi.is_mut = true;
      t->st->fields.push_back (fi);
    }
  return t;
}

/* array{data: p, len: n}: an untyped array made of its fields, which a cast
   to []T gives the type of its elements.  */

static Value
lower_untyped_array (FnCtx &fc, Expr *e)
{
  if (fc.unsafe_depth == 0 && !fc.discard
      && unsafe_rule (fc, e->loc, Upstream::none,
		      "an array can only be made of "
		      "its fields in %<unsafe%> blocks"))
    return error_value ();
  std::map<std::string, tree> vals;
  for (size_t i = 0; i < e->args.size (); i++)
    {
      std::string n = i < e->names.size () ? e->names[i] : "";
      VType *ft = n == "data" ? bt.voidptr
		  : n == "flags" && bt.array_flags ? bt.array_flags
		  : n == "offset" || n == "len" || n == "cap"
		    || n == "element_size" || n == "flags" ? bt.int_ : nullptr;
      if (!ft)
	{
	  error_at (e->args[i]->loc, "unknown field %qs of %<array%>",
		    n.c_str ());
	  return error_value ();
	}
      Value v = lower_expr (fc, e->args[i], ft);
      v = convert_to (fc, v, ft, e->args[i]->loc, "field");
      if (!v.ok ())
	return error_value ();
      vals[n] = v.t;
    }
  tree gt = gcc_array_type ();
  vec<constructor_elt, va_gc> *ce = NULL;
  for (tree f = TYPE_FIELDS (gt); f; f = DECL_CHAIN (f))
    {
      auto it = vals.find (IDENTIFIER_POINTER (DECL_NAME (f)));
      CONSTRUCTOR_APPEND_ELT (ce, f, it == vals.end ()
				     ? build_zero_cst (TREE_TYPE (f))
				     : fold_convert (TREE_TYPE (f),
						     it->second));
    }
  return Value (build_constructor (gt, ce), array_of (bt.void_));
}

/* Whether the code being lowered may make a value of type T with the literal
   E, as another module may declare the struct private or @[noinit].  Returns
   false after reporting an error.  */

static bool
visible_literal_ok (FnCtx &fc, Expr *e, VType *t)
{
  /* Not the values that the compiler makes itself.  */
  if (fc.implicit_zero || fc.type_zero || (!e->type && e->args.empty ()))
    return true;
  VType *u = unalias (t);
  while ((u->kind == TK_PTR || u->kind == TK_OPTION || u->kind == TK_RESULT)
	 && u->elem)
    u = unalias (u->elem);
  if (u->kind != TK_STRUCT || u->is_c || !u->decl || !u->mod || !fc.mod
      || u->mod == fc.mod)
    return true;
  const TypeRef *tr = e->type;
  while (tr && (tr->kind == TR_PTR || tr->kind == TR_OPTION))
    tr = tr->elem;
  /* The type that the code names, and not what T is in a generic function
     or an alias of it.  */
  if (tr && tr->kind == TR_NAME && !tr->mod.empty () && !u->decl->is_pub
      && !fc.mod->is_vlib && unalias (t) == t)
    {
      /* The official compiler does not look at generic ones.  */
      if (stricter_rule (e->loc, u->generic_of ? Upstream::none
			 : Upstream::error, "struct %<%s.%s%> was declared as "
			 "private to module %qs, so it cannot be used inside "
			 "module %qs", u->mod->path.c_str (),
			 u->decl->name.c_str (), u->mod->path.c_str (),
			 fc.mod->path.c_str ()))
	return false;
    }
  if (u->st && find_attr (u->decl->attrs, "noinit"))
    {
      error_at (e->loc, "struct %qs is declared with a %<@[noinit]%> "
		"attribute, so it cannot be initialized with %<%s{}%>",
		t->name.c_str (), t->name.c_str ());
      return false;
    }
  return true;
}

Value
lower_struct_init (FnCtx &fc, Expr *e, VType *expected)
{
  if (e->type && e->type->kind == TR_NAME && e->type->mod.empty ()
      && e->type->name == "array" && e->type->args.empty ()
      && !bt.array_struct && !fc.subst.count ("array"))
    return lower_untyped_array (fc, e);
  VType *t = nullptr;
  if (e->type)
    {
      /* Anonymous union literal: the expected type gives the layout, as
	 that of the value of a branch.  */
      if (e->type->kind == TR_ANON_UNION && !e->type->anon && expected)
	t = expected;
      else if ((e->type->kind == TR_ANON_STRUCT
		|| e->type->kind == TR_ANON_UNION) && !e->type->anon)
	{
	  /* Anonymous struct literal: the expected type gives the
	     layout.  */
	  bool is_union = e->type->kind == TR_ANON_UNION;
	  if (!expected)
	    {
	      /* Infer an anonymous struct type from the field values.  */
	      if (e->positional)
		{
		  error_at (e->loc, "cannot infer the type of an anonymous "
				    "struct literal");
		  return error_value ();
		}
	      if (is_union && e->args.size () > 1)
		{
		  error_at (e->loc, "a union literal initializes at most one "
				    "member");
		  return error_value ();
		}
	      std::vector<Value> vals;
	      std::vector<std::pair<std::string, VType *> > fields;
	      for (size_t i = 0; i < e->args.size (); i++)
		{
		  Value v = default_literal (lower_expr (fc, e->args[i]));
		  if (!v.ok ())
		    return error_value ();
		  vals.push_back (v);
		  fields.push_back (std::make_pair (e->names[i], v.type));
		}
	      VType *at = anon_struct_of (fields, is_union);
	      complete_struct (at);
	      vec<constructor_elt, va_gc> *ce = NULL;
	      for (size_t i = 0; i < vals.size (); i++)
		CONSTRUCTOR_APPEND_ELT (ce, at->st->fields[i].field, vals[i].t);
	      return Value (build_constructor (gcc_type (at), ce), at);
	    }
	  t = expected;
	}
      else
	t = fc.resolve (e->type);
    }
  else
    t = expected;
  if (!t || is_error (t))
    {
      if (!t)
	error_at (e->loc, "cannot infer the type of the struct literal");
      return error_value ();
    }
  VType *u = unalias (t);
  if (unknown_c_layout (u, e->loc))
    return error_value ();
  if (!visible_literal_ok (fc, e, t))
    return error_value ();
  if (u->kind == TK_ENUM && e->type && e->type->kind == TR_NAME
      && !fc.subst.count (e->type->name) && !translated_code (fc))
    {
      error_at (e->loc, "cannot initialize enums");
      return error_value ();
    }
  /* As with the official compiler, the zero value of a function type, which
     is no function, is no literal.  */
  if (u->kind == TK_FN && e->type && e->type->kind == TR_NAME
      && !fc.subst.count (e->type->name))
    {
      error_at (e->loc, "functions must be defined, not instantiated like "
		"structs");
      return error_value ();
    }
  /* The literal for the type that a reference or an option holds, rather
     than for the type that it names.  */
  auto inner = [&] (VType *it) {
    TypeRef *saved = e->type;
    e->type = nullptr;
    Value v = lower_struct_init (fc, e, it);
    e->type = saved;
    return v;
  };
  if (u->kind == TK_PTR)
    {
      /* T{} of a generic T that is a reference to a number, a string or
	 the like: the official compiler makes a null reference, which safe
	 code has none of, so gvc one to a zero value, but for
	 -fv-issue-compatible.  References to aggregates, and to such
	 references, are allocated.  */
      VType *pe = unalias (u->elem);
      if (e->args.empty () && !e->c && !e->positional
	  && pe->kind != TK_STRUCT && pe->kind != TK_SUM
	  && pe->kind != TK_ARRAY && pe->kind != TK_FIXED
	  && pe->kind != TK_MAP && pe->kind != TK_PTR && pe->kind != TK_IFACE)
	{
	  if (flag_v_issue_compatible)
	    return Value (build_int_cst (gcc_type (t), 0), t);
	  return heap_box (fc, zero_val (u->elem));
	}
      /* Short init for a &T parameter: allocate.  */
      Value v = inner (u->elem);
      if (!v.ok ())
	return v;
      return heap_box (fc, v);
    }
  if (u->kind == TK_OPTION)
    {
      /* ?T{} is none, as V's documentation has it, but for a generic T
	 that is no struct, as with the official compiler: the zero value
	 then, ?int{} of ?T{} say.  */
      VType *pu = unalias (u->elem);
      bool generic_payload = e->type && e->type->kind == TR_OPTION
			     && e->type->elem
			     && e->type->elem->kind == TR_NAME
			     && e->type->elem->mod.empty ()
			     && fc.subst.count (e->type->elem->name);
      if (e->args.empty () && !e->c
	  && (!generic_payload || pu->kind == TK_STRUCT
	      || pu->kind == TK_SUM || pu->kind == TK_IFACE))
	return option_none (t);
      Value v = inner (u->elem);
      return wrap_option (fc, v, t, e->loc);
    }
  /* T{} of a generic T that is a map or an array, as a literal of it;
     the literal itself stays as it is for the other instances.  */
  if (u->kind == TK_MAP)
    {
      Expr lit = *e;
      lit.kind = E_MAP_LIT;
      return lower_map_lit (fc, &lit, t);
    }
  if (u->kind == TK_ARRAY || u->kind == TK_FIXED)
    {
      Expr lit = *e;
      lit.kind = E_ARRAY_INIT;
      return lower_array_lit (fc, &lit, t);
    }
  /* string{}, `T{}` of a generic T say: the empty string, whose bytes
     are there, as with the official compiler.  */
  if (u->kind == TK_STRING && e->args.empty ())
    return zero_val (t);
  if (u->kind == TK_STRING && !e->positional)
    {
      /* string{str: p, len: n} in low level code.  */
      if (fc.unsafe_depth == 0 && !fc.discard && !translated_code (fc)
	  && unsafe_rule (fc, e->loc, Upstream::none, "a string made from its "
			  "fields is only allowed in %<unsafe%> code, as "
			  "nothing checks its length"))
	return error_value ();
      tree gt = gcc_string_type ();
      vec<constructor_elt, va_gc> *ce = NULL;
      for (size_t i = 0; i < e->names.size (); i++)
	{
	  tree f = NULL_TREE;
	  for (tree x = TYPE_FIELDS (gt); x; x = DECL_CHAIN (x))
	    if (e->names[i] == IDENTIFIER_POINTER (DECL_NAME (x)))
	      f = x;
	  if (!f)
	    {
	      error_at (e->args[i]->loc, "string has no field %qs",
			e->names[i].c_str ());
	      return error_value ();
	    }
	  VType *ft = e->names[i] == "str" ? bt.byteptr : bt.int_;
	  Value v = convert_to (fc, lower_expr (fc, e->args[i], ft), ft,
				e->args[i]->loc);
	  if (!v.ok ())
	    return error_value ();
	  CONSTRUCTOR_APPEND_ELT (ce, f, fold_convert (TREE_TYPE (f), v.t));
	}
      return Value (build_constructor (gt, ce), t);
    }
  /* Sum{}, as with the official compiler: the zero value of its first
     variant, an allocated one for a reference.  */
  if (u->kind == TK_SUM && e->args.empty () && !e->c && !e->positional
      && !sum_variants (u).empty () && sum_variants (u)[0])
    {
      VType *v0 = sum_variants (u)[0];
      const std::vector<std::string> &vn = sum_variant_names (u);
      bool named = !vn.empty () && !vn[0].empty () && vn[0] != v0->name;
      if (!named)
	{
	  VType *u0 = unalias (v0);
	  Value z = u0->kind == TK_STRUCT || u0->kind == TK_PTR
		    || u0->kind == TK_ARRAY || u0->kind == TK_FIXED
		    || u0->kind == TK_MAP || u0->kind == TK_SUM
		    ? inner (v0) : zero_val (v0);
	  if (!z.ok ())
	    return z;
	  return convert_to (fc, z, t, e->loc);
	}
    }
  if (u->kind == TK_SUM || u->kind == TK_IFACE)
    {
      error_at (e->loc, "cannot initialize %qs with a struct literal",
		t->name.c_str ());
      return error_value ();
    }
  if (u->kind != TK_STRUCT)
    {
      /* In a translated file, an enum written Enum{} is zero, as in C,
	 as with the official compiler.  */
      if (e->args.empty () && u->kind == TK_ENUM && fc.file
	  && fc.file->is_translated)
	return Value (build_zero_cst (gcc_type (t)), t);
      if (e->args.empty ())
	return zero_val (t);
      /* As with the official compiler, T{x} of a type parameter that is
	 a number or a bool is x converted to it, a bool true for a
	 non-zero number.  */
      if (!fc.subst.empty () && e->positional && e->args.size () == 1
	  && (is_numeric (u) || u->kind == TK_BOOL))
	{
	  Value x = lower_expr (fc, e->args[0], u->kind == TK_BOOL
						? nullptr : t);
	  if (!x.ok ())
	    return x;
	  if (u->kind == TK_BOOL && is_numeric (unalias (x.type)))
	    {
	      x = default_literal (x);
	      return Value (fold_convert (gcc_type (t),
					  build2 (NE_EXPR, boolean_type_node,
						  x.t, build_zero_cst
							 (TREE_TYPE (x.t)))),
			    t);
	    }
	  return convert_to (fc, x, t, e->loc);
	}
      error_at (e->loc, "%qs is not a struct", t->name.c_str ());
      return error_value ();
    }
  /* A literal of a generic struct without its type arguments takes them
     from the types of its fields, as V's documentation has it.  */
  if (u->is_generic_template && !e->args.empty ())
    {
      resolve_struct (u);
      std::map<std::string, VType *> got;
      if (u->st)
	for (size_t i = 0; i < e->args.size (); i++)
	  {
	    const FieldInfo *fi = nullptr;
	    if (e->positional)
	      fi = i < u->st->fields.size () ? &u->st->fields[i] : nullptr;
	    else if (i < e->names.size ())
	      for (auto &f : u->st->fields)
		if (f.name == e->names[i])
		  fi = &f;
	    if (!fi || !fi->type)
	      continue;
	    VType *at = expr_type_quiet (fc, e->args[i]);
	    if (!at)
	      continue;
	    if (at->kind == TK_INT_LIT)
	      at = bt.int_;
	    else if (at->kind == TK_FLOAT_LIT)
	      at = bt.f64;
	    unify (fi->type, at, got);
	  }
      std::vector<VType *> targs;
      for (auto &gp : u->generic_params)
	if (got.count (gp) && got[gp])
	  targs.push_back (got[gp]);
      if (targs.size () == u->generic_params.size ())
	if (VType *inst = instantiate_struct (u, targs, e->loc))
	  if (!is_error (inst))
	    {
	      t = inst;
	      u = unalias (t);
	    }
    }
  if (u->is_generic_template)
    {
      error_at (e->loc, "generic struct %qs needs type arguments",
		t->name.c_str ());
      return error_value ();
    }
  resolve_struct (u);
  complete_struct (u);
  /* As with the official compiler, a schema of attributes is no value.  */
  if (u->decl && find_attr (u->decl->attrs, "attribute") && !fc.implicit_zero)
    {
      error_at (e->loc, "cannot initialize struct %qs marked with "
		"%<@[attribute]%>", u->name.c_str ());
      return error_value ();
    }
  if (!fc.discard)
    {
      if (u->decl)
	report_deprecation (e->loc, "struct",
			    u->mod && u->mod->path != "main"
			    ? u->mod->path + "." + u->decl->name
			    : u->decl->name, u->decl->attrs);
      for (size_t i = 0; i < e->names.size (); i++)
	report_field_deprecation (fc, u, e->names[i], e->args[i]->loc);
    }
  for (size_t i = 0; i < e->names.size (); i++)
    if (!check_visible_field (fc, u, e->names[i], e->args[i]->loc))
      return error_value ();
  if (e->positional)
    for (size_t i = 0; i < e->args.size () && i < u->st->fields.size (); i++)
      {
	const FieldInfo &f = u->st->fields[i];
	/* The official compiler only looks at the names.  */
	if (!f.is_pub && !f.is_global && !u->is_c && !u->in_c_struct
	    && u->mod && !may_use_private (fc, u->mod)
	    && stricter_rule (e->args[i]->loc, Upstream::none,
			      "field %<%s.%s%> is not public",
			      u->name.c_str (), f.name.c_str ()))
	  return error_value ();
      }
  tree gt = gcc_type (u);
  /* Gather explicit initializers.  */
  std::map<std::string, Expr *> named;
  std::map<std::string, std::vector<std::pair<std::string, Expr *> > >
    promoted;
  /* As with the official compiler, the fields that the literal gives are
     evaluated first, in its order, then those that it gives a part of by
     the names that they promote, then the others that have a default value,
     and then the rest.  */
  std::vector<std::string> given, given_parts;
  if (e->positional)
    {
      size_t k = 0;
      for (auto &f : u->st->fields)
	{
	  if (k >= e->args.size ())
	    break;
	  given.push_back (f.name);
	  named[f.name] = e->args[k++];
	}
      if (k < e->args.size ())
	error_at (e->loc, "too many values in the literal of %qs",
		  t->name.c_str ());
    }
  else
    for (size_t i = 0; i < e->names.size (); i++)
      {
	std::string n = e->names[i];
	bool direct = false;
	for (auto &f : u->st->fields)
	  if (f.name == n)
	    direct = true;
	if (!direct && (u->is_c || u->in_c_struct) && !n.empty ()
	    && n[0] == '@')
	  {
	    n = plain_name (n);
	    for (auto &f : u->st->fields)
	      if (f.name == n)
		direct = true;
	  }
	if (direct)
	  {
	    given.push_back (n);
	    named[n] = e->args[i];
	    continue;
	  }
	/* A field promoted from an embedded struct, or from an embedded
	   reference to one, which the literal makes, as with the official
	   compiler.  */
	bool found = false;
	auto embedded = [] (VType *x) {
	  x = unalias (x);
	  if (x->kind == TK_PTR && x->elem)
	    x = unalias (x->elem);
	  return x;
	};
	for (auto &f : u->st->fields)
	  if (f.is_embed && embedded (f.type)->kind == TK_STRUCT)
	    {
	      VType *et = embedded (f.type);
	      resolve_struct (et);
	      std::function<bool (VType *)> has = [&] (VType *s) -> bool {
		resolve_struct (s);
		for (auto &g : s->st->fields)
		  {
		    if (g.name == n)
		      return true;
		    if (g.is_embed && unalias (g.type)->kind == TK_STRUCT
			&& has (unalias (g.type)))
		      return true;
		  }
		return false;
	      };
	      if (has (et))
		{
		  given_parts.push_back (f.name);
		  promoted[f.name].push_back (std::make_pair (n, e->args[i]));
		  found = true;
		  break;
		}
	    }
	if (!found)
	  error_at (e->args[i]->loc, "struct %qs has no field %qs",
		    t->name.c_str (), n.c_str ());
      }
  tree base = NULL_TREE;
  /* The struct of BASE, when it is another struct type than T: its fields
     supply the same named fields of T.  */
  VType *base_st = nullptr;
  if (e->c)
    {
      Value b = lower_expr (fc, e->c, t);
      if (!b.ok ())
	return error_value ();
      while (unalias (b.type)->kind == TK_PTR
	     && unalias (unalias (b.type)->elem)->kind == TK_STRUCT)
	b = deref (b);
      VType *ub = unalias (b.type);
      if (ub != u && ub->kind == TK_STRUCT && ub->st)
	{
	  resolve_struct (ub);
	  base_st = ub;
	}
      else
	{
	  b = convert_to (fc, b, t, e->c->loc, "struct update");
	  if (!b.ok ())
	    return error_value ();
	}
      /* The base is read before the fields that the literal gives, which
	 may change it.  */
      bool changes = false;
      for (Expr *x : e->args)
	changes |= may_change_state (x);
      base = changes ? read_now (fc, b.t) : save_to_tmp (fc, b.t);
    }
  vec<constructor_elt, va_gc> *ce = NULL;
  bool bad = false;
  bool union_default = false;
  /* As with the official compiler: one would write over the other.  */
  if (u->st->is_union && given.size () + given_parts.size () > 1
      && !fc.discard)
    error_at (e->loc, "union %qs can have only one field initialised",
	      t->name.c_str ());
  std::vector<size_t> order;
  {
    std::set<size_t> placed;
    auto place = [&] (size_t k) {
      if (placed.insert (k).second)
	order.push_back (k);
    };
    auto &fields = u->st->fields;
    if (!u->st->is_union)
      {
	for (auto *names : { &given, &given_parts })
	  for (auto &n : *names)
	    for (size_t k = 0; k < fields.size (); k++)
	      if (fields[k].name == n)
		place (k);
	for (size_t k = 0; k < fields.size (); k++)
	  if (fields[k].def)
	    place (k);
      }
    for (size_t k = 0; k < fields.size (); k++)
      place (k);
  }
  /* The field of the struct that the literal updates that gives the field F:
     of another struct than T, one of the same name and type, or of another
     type of number.  */
  auto in_base = [&] (const FieldInfo &f) -> const FieldInfo * {
    if (!base || !base_st)
      return base ? &f : nullptr;
    for (auto &bf : base_st->st->fields)
      if (bf.name == f.name
	  && (same_type (bf.type, f.type)
	      || unalias (bf.type) == unalias (f.type)
	      || (is_numeric (unalias (bf.type))
		  && is_numeric (unalias (f.type)))))
	return &bf;
    return nullptr;
  };
  /* Whether GIVEN has each field of the embedded struct S, which then needs
     no value of its own.  */
  std::function<bool (VType *, const std::vector<std::pair<std::string,
							    Expr *> > &)>
    all_given = [&] (VType *s, const std::vector<std::pair<std::string,
							   Expr *> > &given_) {
      if (s->kind == TK_PTR && s->elem)
	s = unalias (s->elem);
      if (s->kind != TK_STRUCT)
	return false;
      resolve_struct (s);
      for (auto &g : s->st->fields)
	{
	  bool has = false;
	  for (auto &p : given_)
	    has |= p.first == g.name;
	  if (!has && !(g.is_embed && all_given (unalias (g.type), given_)))
	    return false;
	}
      return true;
    };
  /* The members of a union that get their default values after the ones
     that the literal gives.  */
  vec<constructor_elt, va_gc> *late = NULL;
  for (size_t field_number : order)
    {
      auto &f = u->st->fields[field_number];
      Value v;
      bool late_member = false;
      auto it = named.find (f.name);
      if (it != named.end ())
	{
	  VType *sh = unalias (f.type);
	  tree sblk;
	  std::string sname;
	  VType *st = nullptr;
	  bool from_shared = sh->kind == TK_SHARED
			     && shared_block (fc, strip_parens (it->second),
					      &sblk, &sname, &st);
	  if (st && unalias (st)->kind == TK_SHARED)
	    st = unalias (st)->elem;
	  if (from_shared
	      && TYPE_MAIN_VARIANT (TREE_TYPE (sblk))
		 == TYPE_MAIN_VARIANT (gcc_type (f.type)))
	    /* Another shared value of the type: the field shares it, as
	       with the official compiler.  */
	    v = Value (sblk, f.type);
	  else if (from_shared && st && unalias (sh->elem)->kind == TK_IFACE
		   && unalias (st)->kind != TK_IFACE
		   && type_implements (st, unalias (sh->elem)))
	    {
	      /* A shared interface of another shared value refers to that
		 value, under its lock, as with the official compiler.  */
	      tree sb = save_to_tmp (fc, sblk);
	      tree sbt = TREE_TYPE (TREE_TYPE (sb));
	      tree smf = TYPE_FIELDS (sbt), svf = DECL_CHAIN (smf);
	      tree src = build_simple_mem_ref (sb);
	      Value obj (build_fold_addr_expr
			   (build3 (COMPONENT_REF, TREE_TYPE (svf), src, svf,
				    NULL_TREE)), ptr_to (st));
	      Value iv = to_iface (fc, obj, sh->elem, it->second->loc);
	      if (iv.ok ())
		{
		  tree p = new_shared_block (fc, f.type, iv.t);
		  tree mf = TYPE_FIELDS (TREE_TYPE (TREE_TYPE (p)));
		  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (mf),
				  build3 (COMPONENT_REF, TREE_TYPE (mf),
					  build_simple_mem_ref (p), mf,
					  NULL_TREE),
				  build3 (COMPONENT_REF, TREE_TYPE (smf), src,
					  smf, NULL_TREE)));
		  v = Value (p, f.type);
		}
	      else
		v = iv;
	    }
	  else if (sh->kind == TK_SHARED)
	    {
	      /* A shared field gets a lock of its own.  */
	      v = lower_expr (fc, it->second, sh->elem);
	      v = convert_to (fc, v, sh->elem, it->second->loc, "field value");
	      if (v.ok ())
		v = Value (new_shared_block (fc, f.type, v.t), f.type);
	    }
	  else
	    {
	      /* As the official V compiler has it, a mutable field does not
		 share a constant array or map.  */
	      Expr *x = it->second;
	      if (f.is_mut && fc.unsafe_depth == 0 && !fc.discard
		  && x->kind == E_IDENT && !fc.lookup_var (x->name) && fc.mod
		  && find_const (fc.mod, x->name))
		{
		  if (sh->kind == TK_ARRAY)
		    error_at (x->loc, "cannot assign a const array to mut struct "
			      "field, call %<clone%> method (or use "
			      "%<unsafe%>)");
		  else if (sh->kind == TK_MAP)
		    error_at (x->loc, "cannot assign a const map to mut struct "
			      "field, call %<clone%> method (or use a "
			      "reference)");
		}
	      /* Not of the literal that the last arguments of a call make, nor
		 of a @[heap] struct.  */
	      if (e->type && unalias (f.type)->kind == TK_PTR
		  && !(u->st && u->st->is_heap))
		check_ref_param_given (fc, it->second);
	      v = lower_expr (fc, it->second, f.type);
	      v = implicit_slice_clone (fc, strip_parens (it->second), v,
					f.is_mut);
	      v = convert_to (fc, v, f.type, it->second->loc, "field value");
	    }
	}
      else if (promoted.count (f.name) && (f.def || in_base (f)))
	{
	  /* The embedded struct of what the literal updates, or its default,
	     of which the literal gives some fields, as with the official
	     compiler.  */
	  Value d = in_base (f) ? Value (build3 (COMPONENT_REF,
						 TREE_TYPE (in_base (f)->field),
						 base, in_base (f)->field,
						 NULL_TREE), f.type)
		    : lower_field_default (fc, f, u);
	  if (d.ok () && d.t)
	    {
	      tree tmp = fc.tmp (TREE_TYPE (d.t));
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (tmp), tmp, d.t));
	      /* Of a default that is a reference, which others have too, the
		 literal gets a copy of what it refers to.  */
	      VType *dt = unalias (f.type);
	      tree whole = tmp;
	      Value copy;
	      if (dt->kind == TK_PTR && dt->elem)
		{
		  Value init = lower_struct_init (fc, new_expr (E_STRUCT_INIT,
								e->loc),
						  dt->elem);
		  if (!init.ok ())
		    return error_value ();
		  copy = heap_box (fc, init);
		  whole = build_simple_mem_ref (copy.t);
		  fc.add (build3 (COND_EXPR, void_type_node,
				  build2 (NE_EXPR, boolean_type_node, tmp,
					  build_zero_cst (TREE_TYPE (tmp))),
				  build2 (MODIFY_EXPR, TREE_TYPE (whole),
					  whole, build_simple_mem_ref (tmp)),
				  build_empty_stmt (UNKNOWN_LOCATION)));
		  dt = unalias (dt->elem);
		}
	      for (auto &p : promoted[f.name])
		{
		  VType *pft = nullptr;
		  tree place = promoted_place (whole, dt, p.first, &pft);
		  if (!place)
		    continue;
		  Value pv = lower_expr (fc, p.second, pft);
		  pv = convert_to (fc, pv, pft, p.second->loc, "field value");
		  if (!pv.ok ())
		    {
		      bad = true;
		      continue;
		    }
		  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (place), place, pv.t));
		}
	      v = copy.t ? Value (fold_convert (gcc_type (f.type), copy.t),
				  f.type) : Value (tmp, f.type);
	    }
	  else
	    v = d;
	}
      else if (promoted.count (f.name)
	       && (!base_st || all_given (unalias (f.type), promoted[f.name])))
	{
	  /* Build the embedded struct from promoted field values.  */
	  Expr *sub = new_expr (E_STRUCT_INIT, e->loc);
	  for (auto &p : promoted[f.name])
	    {
	      sub->names.push_back (p.first);
	      sub->args.push_back (p.second);
	    }
	  VType *ft = unalias (f.type);
	  if (ft->kind == TK_PTR && ft->elem)
	    {
	      v = lower_struct_init (fc, sub, ft->elem);
	      if (v.ok ())
		v = heap_box (fc, v);
	      if (v.ok ())
		v = Value (fold_convert (gcc_type (f.type), v.t), f.type);
	    }
	  else
	    v = lower_struct_init (fc, sub, f.type);
	}
      else if (base && !base_st)
	v = Value (build3 (COMPONENT_REF, TREE_TYPE (f.field), base, f.field,
			   NULL_TREE), f.type);
      else if (const FieldInfo *bf = base_st ? in_base (f) : nullptr)
	{
	  Value bv (build3 (COMPONENT_REF, TREE_TYPE (bf->field), base,
			    bf->field, NULL_TREE), bf->type);
	  bv.through_union = base_st->st->is_union && !base_st->is_c;
	  if (!union_read_ok (fc, bv, e->c->loc)
	      || !check_visible_field (fc, base_st, bf->name, e->c->loc))
	    v = error_value ();
	  else
	    {
	      /* The official compiler takes any number for another, and gives
		 the field garbage.  */
	      if (!number_widens (bv.type, f.type) && !fc.discard
		  && stricter_rule (e->c->loc, Upstream::none, "cannot use "
				    "%qs as %qs in struct update",
				    bv.type->name.c_str (),
				    f.type->name.c_str ()))
		v = error_value ();
	      else
		v = convert_to (fc, bv, f.type, e->c->loc, "struct update");
	    }
	}
      else if (base_st && !u->st->is_union)
	{
	  /* As V's documentation has it, a default value does not stand for
	     what the other struct lacks.  */
	  if (!fc.discard)
	    error_at (e->c->loc, "struct %qs is not compatible with struct "
		      "%qs", base_st->name.c_str (), t->name.c_str ());
	  return error_value ();
	}
      else
	{
	  /* Not in the default that the compiler gives a value, of a
	     missing map key say.  */
	  if (f.attrs && find_attr (*f.attrs, "required") && !fc.implicit_zero
	      && !fc.type_zero)
	    error_at (e->loc, "field %<%s.%s%> must be initialized",
		      t->name.c_str (), f.name.c_str ());
	  /* As with the official compiler, a union literal that gives no
	     member a value gives its first member with a default value
	     that value.  */
	  if (u->st->is_union)
	    {
	      /* The official compiler then gives the others their default
		 values too, over what the literal gives.  */
	      if (!f.def || (!flag_v_issue_compatible
			     && (!named.empty () || base || union_default)))
		continue;
	      union_default = true;
	      late_member = flag_v_issue_compatible;
	    }
	  VType *ft = unalias (f.type);
	  /* As the official V compiler has it, a reference field without a
	     default value cannot be left null, also in unsafe code, which it
	     checks only in literals of structs that are no instances of
	     generic ones, and not for C's pointers; nor, outside unsafe code,
	     can a function or interface field, which the official compiler
	     only notes.  */
	  struct Saved
	  {
	    bool &flag, value;
	    ~Saved () { flag = value; }
	  } saved_gd = { fc.generic_defaults, fc.generic_defaults };
	  if (u->generic_of)
	    fc.generic_defaults = true;
	  if (!f.def && !u->is_c && !u->in_c_struct && !fc.discard
	      && !fc.implicit_zero && !translated_code (fc))
	    {
	      if (ft->kind == TK_PTR)
		stricter_rule (e->loc, fc.generic_defaults || fc.type_zero
				       || f.is_c_ptr
				       ? Upstream::none : Upstream::error,
			       "reference field %<%s.%s%> must be "
			       "initialized", t->name.c_str (),
			       f.name.c_str ());
	      else if (ft->kind == TK_IFACE && fc.unsafe_depth == 0)
		stricter_rule (e->loc, Upstream::note,
			       "interface field %<%s.%s%> must be initialized",
			       t->name.c_str (), f.name.c_str ());
	      else if (ft->kind == TK_FN && fc.unsafe_depth == 0)
		stricter_rule (e->loc, Upstream::note,
			       "uninitialized %<fn%> struct fields are not "
			       "allowed, since they can result in segfaults; "
			       "use %<?fn%> or %<@[required]%> or initialize "
			       "the field %<%s.%s%> with %<=%> (if you "
			       "absolutely want to have unsafe function "
			       "pointers, use %<= unsafe { nil }%>)",
			       t->name.c_str (), f.name.c_str ());
	      else if ((ft->kind == TK_FIXED || ft->kind == TK_SUM)
		       && fc.unsafe_depth == 0)
		{
		  std::string in;
		  if (const char *k = null_in_zero (f.type, &in, false))
		    unsafe_rule (fc, e->loc, Upstream::none,
				 "field %<%s.%s%> must be initialized: its "
				 "zero value holds a null %s",
				 t->name.c_str (), f.name.c_str (), k);
		}
	    }
	  if (ft->kind == TK_SHARED)
	    {
	      FieldInfo inner = f;
	      inner.type = ft->elem;
	      Value iv = lower_field_default (fc, inner, u);
	      if (iv.ok () && !iv.t)
		iv = zero_val (ft->elem);
	      v = iv.ok () ? Value (new_shared_block (fc, f.type, iv.t), f.type)
		  : iv;
	    }
	  else if (!f.def && ft->kind != TK_STRING && ft->kind != TK_STRUCT
		   && ft->kind != TK_OPTION && ft->kind != TK_FIXED
		   && ft->kind != TK_CHAN && ft->kind != TK_SUM
		   && ft->kind != TK_MAP
		   && (ft->kind != TK_ENUM
		       || initializer_zerop (zero_val (f.type).t)))
	    continue;
	  else
	    v = lower_field_default (fc, f, u);
	}
      if (!v.ok ())
	{
	  bad = true;
	  continue;
	}
      if (!v.t)
	continue;
      if (TREE_SIDE_EFFECTS (v.t) && !fc.discard)
	v.t = save_to_tmp (fc, v.t);
      /* What a later field of the literal may change is read now.  */
      else if (it != named.end ())
	for (size_t k = 0; k < e->args.size (); k++)
	  if (e->args[k] == it->second && later_changes (e->args, k))
	    {
	      v.t = read_now (fc, v.t);
	      break;
	    }
      if (late_member)
	{
	  CONSTRUCTOR_APPEND_ELT (late, f.field, v.t);
	  continue;
	}
      CONSTRUCTOR_APPEND_ELT (ce, f.field, v.t);
    }
  if (bad)
    return error_value ();
  /* A constructor has its fields in the order of their declaration.  */
  if (ce && !u->st->is_union)
    {
      std::map<tree, size_t> number;
      for (size_t k = 0; k < u->st->fields.size (); k++)
	number[u->st->fields[k].field] = k;
      std::stable_sort (ce->address (), ce->address () + ce->length (),
			[&] (const constructor_elt &a, const constructor_elt &b)
			{
			  return number[a.index] < number[b.index];
			});
    }
  /* An initialized object keeps the last one alone.  */
  if (late && fc.in_init)
    {
      constructor_elt last = late->last ();
      vec_safe_truncate (ce, 0);
      CONSTRUCTOR_APPEND_ELT (ce, last.index, last.value);
    }
  else if (late)
    for (auto &elt : *late)
      CONSTRUCTOR_APPEND_ELT (ce, elt.index, elt.value);
  /* What a union literal does not initialize is cleared, as V's
     documentation has it for unions that may hold an interface, which is
     then none, rather than what the stack held.  */
  if (u->st->is_union && ce && !fc.in_init && !fc.discard
      && (holds_interface (u)
	  || ce->length () != 1
	  || !tree_int_cst_equal (TYPE_SIZE (TREE_TYPE ((*ce)[0].index)),
				  TYPE_SIZE (gt))))
    {
      tree tmp = fc.tmp (gt);
      fc.add (build2 (MODIFY_EXPR, gt, tmp, build_constructor (gt, NULL)));
      for (auto &elt : *ce)
	fc.add (build2 (MODIFY_EXPR, TREE_TYPE (elt.index),
			build3 (COMPONENT_REF, TREE_TYPE (elt.index), tmp,
				elt.index, NULL_TREE), elt.value));
      return Value (tmp, t);
    }
  tree c = build_constructor (gt, ce);
  bool all_const = true;
  if (ce)
    for (auto &elt : *ce)
      if (!TREE_CONSTANT (elt.value))
	all_const = false;
  if (all_const && ce)
    TREE_CONSTANT (c) = 1;
  return Value (c, t);
}

/* ---------------------------------------------------------------------
   Arrays.  */

Value
make_array_from (FnCtx &fc, VType *arr_type, const std::vector<tree> &elems)
{
  VType *et = unalias (arr_type)->elem;
  if (elems.empty ())
    return Value (build_constructor (gcc_array_type (), NULL), arr_type);
  tree egt = gcc_type (et);
  tree at = build_array_type_nelts (egt, elems.size ());
  vec<constructor_elt, va_gc> *ce = NULL;
  for (size_t i = 0; i < elems.size (); i++)
    CONSTRUCTOR_APPEND_ELT (ce, size_int (i), elems[i]);
  tree tmp = fc.tmp (at);
  v_mark_addressable (tmp);
  fc.add (build2 (MODIFY_EXPR, at, tmp, build_constructor (at, ce)));
  return Value (build_call_n (rt ("__v_array_from"), 4,
			      isize_cst (elems.size ()), elem_size_tree (et),
			      build_fold_addr_expr (tmp),
			      build_int_cst (integer_type_node,
					     !type_contains_pointers (et))),
		arr_type);
}

/* Whether E, the initializer of the elements of an array, mentions their
   index: `index', and with IT also `it'.  */

static bool
mentions_index (Expr *e, bool it)
{
  if (!e)
    return false;
  if (e->kind == E_IDENT && (e->name == "index" || (it && e->name == "it")))
    return true;
  if (e->kind == E_FN_LIT)
    return false;
  if (mentions_index (e->a, it) || mentions_index (e->b, it)
      || mentions_index (e->c, it))
    return true;
  for (auto *x : e->args)
    if (mentions_index (x, it))
      return true;
  for (auto *x : e->rargs)
    if (mentions_index (x, it))
      return true;
  return false;
}

/* Whether the default value E of a field is a null one, `unsafe { nil }'.  */

static bool
null_default_p (Expr *e)
{
  e = strip_parens (e);
  while (e && e->kind == E_UNSAFE && e->block && e->block->stmts.size () == 1
	 && e->block->stmts[0]->kind == S_EXPR)
    e = strip_parens (e->block->stmts[0]->expr);
  return e && e->kind == E_NIL;
}

/* What a null zero value of type T is, for the error messages: a
   reference, a function or an interface; null if the zero value of T is
   not null.  */

const char *
null_zero_kind (VType *t)
{
  VType *u = unalias (t);
  return u->kind == TK_PTR ? "reference" : u->kind == TK_FN ? "function"
	 : u->kind == TK_IFACE ? "interface"
	 : u->kind == TK_SHARED ? "shared" : nullptr;
}

/* Whether the zero value of the struct type U has a null field: a
   reference, a function or an interface without a default value, in U or
   in what it holds by value, named in *FIELD as Struct.field, of the kind
   *KIND (see null_zero_kind).  A shared field, which the default of U
   gives a lock, counts only if LOCKS.  */

bool
zero_struct_null_field (VType *u, std::string *field, const char **kind,
			bool locks)
{
  if (!u || u->kind != TK_STRUCT || u->is_c || !u->st)
    return false;
  resolve_struct (u);
  for (auto &f : u->st->fields)
    {
      if (f.def || !f.type)
	continue;
      VType *ft = unalias (f.type);
      if (ft->kind == TK_SHARED && !locks)
	continue;
      while (ft->kind == TK_FIXED)
	ft = unalias (ft->elem);
      if (const char *k = null_zero_kind (ft))
	{
	  *field = (u->decl ? u->decl->name : u->name) + "." + f.name;
	  *kind = k;
	  return true;
	}
      if (zero_struct_null_field (ft, field, kind, locks))
	return true;
    }
  return false;
}

/* What is null in the zero value of T, for the error messages, or null if
   nothing is: T itself, or a part that it holds by value, a field of which
   is named in *FIELD as Struct.field.  A sum starts out as its first
   variant.  A field with a default value counts only if RAW, where the value
   is all zero bits without the defaults, as does a shared one, and neither
   does where the default is itself a null one, which is written in unsafe
   code.  */

const char *
null_in_zero (VType *t, std::string *field, bool raw, int depth)
{
  VType *u = t ? unalias (t) : nullptr;
  if (!u || is_error (u) || depth > 16)
    return nullptr;
  if (u->kind != TK_SHARED || raw)
    if (const char *k = null_zero_kind (u))
      return k;
  switch (u->kind)
    {
    case TK_FIXED:
      return u->len > 0 ? null_in_zero (u->elem, field, raw, depth + 1)
	     : nullptr;
    case TK_RESULT:
      return null_in_zero (u->elem, field, raw, depth + 1);
    case TK_TUPLE:
      for (VType *x : u->elems)
	if (const char *k = null_in_zero (x, field, raw, depth + 1))
	  return k;
      return nullptr;
    case TK_SUM:
      {
	const std::vector<VType *> &vs = sum_variants (u);
	return vs.empty () || !vs[0] ? nullptr
	       : null_in_zero (vs[0], field, raw, depth + 1);
      }
    case TK_STRUCT:
      if (u->is_c)
	return nullptr;
      resolve_struct (u);
      if (!u->st || u->st->is_union)
	return nullptr;
      for (auto &f : u->st->fields)
	{
	  if (!f.type || (f.def && (!raw || null_default_p (f.def))))
	    continue;
	  std::string inner;
	  if (const char *k = null_in_zero (f.type, &inner, raw, depth + 1))
	    {
	      *field = inner.empty ()
		       ? (u->decl ? u->decl->name : u->name) + "." + f.name
		       : inner;
	      return k;
	    }
	}
      return nullptr;
    default:
      return nullptr;
    }
}

/* Refuse outside unsafe an array made without init:, whose elements of
   type ET would hold null references, functions or interfaces, which the
   official V compiler warns or notes about, but for functions.  FIXED says
   that it is a fixed array.  Returns false after reporting an error.  */

static bool
check_null_elements (FnCtx &fc, VType *et, bool fixed, location_t loc)
{
  if (fc.unsafe_depth > 0 || fc.discard)
    return true;
  VType *ue = unalias (et);
  while (ue->kind == TK_FIXED)
    ue = unalias (ue->elem);
  const char *what = ue->kind == TK_PTR ? "references"
		     : ue->kind == TK_IFACE ? "interfaces"
		     : ue->kind == TK_FN ? "functions" : nullptr;
  Upstream up = ue->kind == TK_FN ? Upstream::none : Upstream::warning;
  if (what && fixed)
    return !unsafe_rule (fc, loc, up, "fixed arrays of %s need to be "
			 "initialized right away (unless inside "
			 "%<unsafe%>)", what);
  if (what)
    return !unsafe_rule (fc, loc, up, "arrays of %s need to be initialized "
			 "right away, therefore %<len:%> cannot be used "
			 "(unless inside %<unsafe%>, or if you also use "
			 "%<init:%>)", what);
  std::string field;
  const char *kind;
  if (ue->kind == TK_SUM && (kind = null_in_zero (ue, &field, false)))
    return !unsafe_rule (fc, loc, Upstream::none, "arrays of %qs need to be "
			 "initialized right away, as its zero value holds a "
			 "null %s (unless inside %<unsafe%>, or if you also "
			 "use %<init:%>)", type_name (et).c_str (), kind);
  if (!zero_struct_null_field (ue, &field, &kind))
    return true;
  return !stricter_rule (loc, Upstream::note, "%s field %qs must be "
			 "initialized (part of struct %qs)", kind,
			 field.c_str (),
			 (ue->decl ? ue->decl->name : ue->name).c_str ());
}

/* Whether the `init:` expression E of an array gives each element a
   value of its own: it calls, makes channels or references, or has
   blocks.  */

static bool
init_evaluates_each (Expr *e)
{
  if (!e)
    return false;
  switch (e->kind)
    {
    case E_CALL: case E_CHAN_INIT: case E_POSTFIX: case E_SPAWN:
    case E_IF: case E_MATCH: case E_OR: case E_UNSAFE: case E_SELECT:
    case E_LOCK: case E_DUMP: case E_COMPTIME_CALL: case E_FN_LIT:
      return true;
    case E_PREFIX:
      if (e->op == T_AMP || e->op == T_ARROW)
	return true;
      break;
    case E_TYPEOF: case E_SIZEOF: case E_OFFSETOF: case E_ISREFTYPE:
      return false;
    default:
      break;
    }
  if (init_evaluates_each (e->a) || init_evaluates_each (e->b)
      || init_evaluates_each (e->c))
    return true;
  for (Expr *x : e->args)
    if (init_evaluates_each (x))
      return true;
  return false;
}

static Value
lower_array_init (FnCtx &fc, Expr *e, VType *expected)
{
  VType *t = e->type ? fc.resolve (e->type) : expected;
  if (!t || is_error (t))
    return error_value ();
  VType *u = unalias (t);
  if (e->type && (u->kind == TK_ARRAY || u->kind == TK_FIXED)
      && refuse_bare_iface (u->elem, e->loc))
    return error_value ();
  Expr *len_e = nullptr, *cap_e = nullptr, *init_e = nullptr;
  for (size_t i = 0; i < e->names.size (); i++)
    {
      if (e->names[i] == "len")
	len_e = e->args[i];
      else if (e->names[i] == "cap")
	cap_e = e->args[i];
      else if (e->names[i] == "init")
	init_e = e->args[i];
      else
	error_at (e->args[i]->loc, "unknown array init field %qs",
		  e->names[i].c_str ());
    }
  if (e->positional && !e->args.empty ())
    {
      /* As with the official compiler, T{a, b} of a type parameter that
	 is an array is the literal of the array of a and b.  */
      if (e->type && e->type->kind == TR_NAME && e->type->mod.empty ()
	  && fc.subst.count (e->type->name)
	  && (u->kind == TK_ARRAY || u->kind == TK_FIXED))
	{
	  /* But the official compiler drops the elements of one that is not
	     of a fixed length.  */
	  if (flag_v_issue_compatible && u->kind == TK_ARRAY)
	    return zero_val (t);
	  Expr *lit = new Expr ();
	  lit->kind = E_ARRAY_LIT;
	  lit->loc = e->loc;
	  lit->args = e->args;
	  lit->flag = u->kind == TK_FIXED;
	  return lower_expr (fc, lit, t);
	}
      error_at (e->loc, "array elements must be written inside %<[...]%>");
      return error_value ();
    }
  VType *et = u->elem;
  if (unknown_c_layout (et, e->loc))
    return error_value ();
  if (!init_e && (u->kind == TK_FIXED ? u->len > 0 : len_e != nullptr)
      && !check_null_elements (fc, et, u->kind == TK_FIXED, e->loc))
    return error_value ();
  tree egt = gcc_type (et);
  if (u->kind == TK_FIXED)
    {
      tree gt = gcc_type (t);
      VType *uet = unalias (et);
      /* Nested fixed arrays give their elements the defaults too.  */
      VType *base = uet;
      while (base->kind == TK_FIXED && base->len > 0)
	base = unalias (base->elem);
      bool need_fill = init_e || base->kind == TK_STRING
		       || (base->kind == TK_STRUCT && !base->is_c)
		       || (base->kind == TK_SUM && type_has_defaults (base))
		       || base->kind == TK_CHAN || base->kind == TK_MAP;
      /* Defaults that are constants are those of the array as a whole, so
	 that the array may initialize a global statically.  */
      if (need_fill && !init_e && u->len > 0
	  && (uet->kind == TK_STRUCT || uet->kind == TK_FIXED
	      || uet->kind == TK_SUM || uet->kind == TK_STRING))
	{
	  fc.push_stmts ();
	  Value d = uet->kind == TK_STRING ? zero_val (et)
		    : default_value (fc, et, e->loc);
	  if (d.ok ())
	    d = convert_to (fc, d, et, e->loc);
	  tree st = fc.pop_stmts ();
	  if (d.ok () && tsi_end_p (tsi_start (st)) && !TREE_SIDE_EFFECTS (d.t)
	      && TYPE_MAIN_VARIANT (TREE_TYPE (d.t)) == TYPE_MAIN_VARIANT (egt)
	      && initializer_constant_valid_p (d.t, egt) != NULL_TREE)
	    {
	      vec<constructor_elt, va_gc> *ce = NULL;
	      CONSTRUCTOR_APPEND_ELT (ce, build2 (RANGE_EXPR, sizetype,
						  size_zero_node,
						  size_int (u->len - 1)), d.t);
	      tree c = build_constructor (gt, ce);
	      TREE_CONSTANT (c) = TREE_CONSTANT (d.t);
	      return Value (c, t);
	    }
	}
      tree tmp = fc.tmp (gt);
      Value z = zero_val (t);
      fc.add (build2 (MODIFY_EXPR, gt, tmp, z.t));
      if (need_fill && u->len > 0)
	{
	  tree idx = fc.tmp (v_int_type ());
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
	  tree top = local_label (fc), brk = local_label (fc);
	  fc.add (build1 (LABEL_EXPR, void_type_node, top));
	  fc.add (build3 (COND_EXPR, void_type_node,
			  build2 (GE_EXPR, boolean_type_node, idx,
				  isize_cst (u->len)),
			  build1 (GOTO_EXPR, void_type_node, brk),
			  build_empty_stmt (e->loc)));
	  fc.push_scope ();
	  fc.declare ("index", bt.int_, idx, false, e->loc)->implicit = true;
	  Value v;
	  if (init_e)
	    v = lower_expr (fc, init_e, et);
	  else
	    v = element_default (fc, et, e->loc);
	  fc.pop_scope ();
	  v = convert_to (fc, v, et, e->loc);
	  if (v.ok ())
	    fc.add (build2 (MODIFY_EXPR, egt,
			    build4 (ARRAY_REF, egt, tmp, idx, NULL_TREE,
				    NULL_TREE), v.t));
	  fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
			  build2 (PLUS_EXPR, v_int_type (), idx,
				  isize_cst (1))));
	  fc.add (build1 (GOTO_EXPR, void_type_node, top));
	  fc.add (build1 (LABEL_EXPR, void_type_node, brk));
	}
      return Value (tmp, t);
    }
  if (u->kind != TK_ARRAY)
    {
      error_at (e->loc, "%qs is not an array type", t->name.c_str ());
      return error_value ();
    }
  tree len = isize_cst (0), cap = isize_cst (0);
  if (len_e)
    {
      Value l = index_value (fc, lower_expr (fc, len_e, bt.int_),
			     len_e->loc);
      if (!l.ok ())
	return error_value ();
      len = save_to_tmp (fc, l.t);
    }
  if (cap_e)
    {
      Value c = index_value (fc, lower_expr (fc, cap_e, bt.int_),
			     cap_e->loc);
      if (!c.ok ())
	return error_value ();
      cap = c.t;
    }
  tree noscan = build_int_cst (integer_type_node,
			       !type_contains_pointers (et));
  VType *uet = unalias (et);
  if (!len_e)
    return Value (build_call_n (rt ("__v_array_new"), 4, len, cap,
				elem_size_tree (et), noscan), t);
  /* Evaluate the initializer for every element when it mentions `index',
     creates values with their own storage (arrays, maps, channels,
     references) or calls, as the official compiler does.  */
  VType *uet0 = unalias (et);
  bool per_elem = init_e
		  && (mentions_index (init_e, true)
		      || init_evaluates_each (init_e)
		      || uet0->kind == TK_ARRAY || uet0->kind == TK_MAP
		      || uet0->kind == TK_CHAN
		      || (uet0->kind == TK_STRUCT && type_contains_pointers (et)));
  /* So are the defaults of the fields of the elements, as with the
     official compiler, which gives each element arrays of its own.  */
  if (!init_e && (type_has_defaults (et) || uet0->kind == TK_CHAN
		  || uet0->kind == TK_MAP))
    per_elem = true;
  if (per_elem)
    {
      tree arr = fc.tmp (gcc_array_type ());
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (arr), arr,
		      build_call_n (rt ("__v_array_new"), 4, len, cap,
				    elem_size_tree (et), noscan)));
      tree idx = fc.tmp (v_int_type ());
      fc.add (build2 (MODIFY_EXPR, v_int_type (), idx, isize_cst (0)));
      tree top = local_label (fc), brk = local_label (fc);
      fc.add (build1 (LABEL_EXPR, void_type_node, top));
      fc.add (build3 (COND_EXPR, void_type_node,
		      build2 (GE_EXPR, boolean_type_node, idx, len),
		      build1 (GOTO_EXPR, void_type_node, brk),
		      build_empty_stmt (e->loc)));
      fc.push_scope ();
      /* As with the official compiler, `it' is the index too, though not
	 in the initializers of fixed arrays.  */
      if (init_e)
	for (const char *n : { "index", "it" })
	  fc.declare (n, bt.int_, idx, false, e->loc)->implicit = true;
      Value v = init_e ? lower_expr (fc, init_e, et)
			: element_default (fc, et, e->loc);
      fc.pop_scope ();
      v = stored_value (fc, v, et, init_e ? init_e->loc : e->loc);
      if (!v.ok ())
	return error_value ();
      tree p = fold_build_pointer_plus (array_data_ptr (arr, et),
					fold_build2 (MULT_EXPR, sizetype,
						     fold_convert (sizetype,
								   idx),
						     TYPE_SIZE_UNIT (egt)));
      fc.add (build2 (MODIFY_EXPR, egt, build_simple_mem_ref (p), v.t));
      fc.add (build2 (MODIFY_EXPR, v_int_type (), idx,
		      build2 (PLUS_EXPR, v_int_type (), idx, isize_cst (1))));
      fc.add (build1 (GOTO_EXPR, void_type_node, top));
      fc.add (build1 (LABEL_EXPR, void_type_node, brk));
      return Value (arr, t);
    }
  Value init;
  if (init_e)
    init = lower_expr (fc, init_e, et);
  else if ((uet->kind == TK_FIXED || uet->kind == TK_SUM)
	   && type_has_defaults (et))
    init = default_value (fc, et, e->loc);
  else if (uet->kind == TK_STRING || uet->kind == TK_OPTION
	   || uet->kind == TK_FIXED
	   || (uet->kind == TK_ENUM && !initializer_zerop (zero_val (et).t)))
    {
      init = zero_val (et);
      /* Zeroed storage is the zero of a fixed array of numbers.  */
      if (init.ok () && uet->kind == TK_FIXED && initializer_zerop (init.t))
	init = Value ();
    }
  else if (uet->kind == TK_STRUCT && !uet->is_c)
    {
      Expr fake;
      fake.kind = E_STRUCT_INIT;
      fake.loc = e->loc;
      bool saved = fc.implicit_zero;
      fc.implicit_zero = true;
      init = lower_struct_init (fc, &fake, et);
      fc.implicit_zero = saved;
    }
  if (init.t)
    {
      init = stored_value (fc, init, et, e->loc);
      if (!init.ok ())
	return error_value ();
      tree tmp = fc.tmp (egt);
      v_mark_addressable (tmp);
      fc.add (build2 (MODIFY_EXPR, egt, tmp, init.t));
      return Value (build_call_n (rt ("__v_array_new_init"), 5, len, cap,
				  elem_size_tree (et),
				  build_fold_addr_expr (tmp), noscan), t);
    }
  return Value (build_call_n (rt ("__v_array_new"), 4, len, cap,
			      elem_size_tree (et), noscan), t);
}

/* T, the type of LIT, `[..]int[1, 2]' say, with the length of each of its
   dimensions written `..' that of the array literal that LIT has there,
   or null.  */

static TypeRef *
counted_fixed_type (TypeRef *t, Expr *lit)
{
  if (!t || t->kind != TR_FIXED)
    return t;
  TypeRef *c = new TypeRef (*t);
  if (!c->size)
    {
      /* Of an array literal only, as with the official compiler.  */
      if (!lit || lit->kind != E_ARRAY_LIT)
	return nullptr;
      long long n = lit->args.size ();
      Expr *sz = new Expr ();
      sz->kind = E_INT;
      sz->loc = t->loc;
      sz->name = std::to_string (n);
      c->size = sz;
    }
  Expr *first = lit && lit->kind == E_ARRAY_LIT && !lit->args.empty ()
		? lit->args[0] : nullptr;
  if (t->elem && t->elem->kind == TR_FIXED)
    {
      c->elem = counted_fixed_type (t->elem, first);
      if (!c->elem)
	return nullptr;
    }
  return c;
}

Value
lower_array_lit (FnCtx &fc, Expr *e, VType *expected)
{
  if (e->kind == E_ARRAY_INIT)
    return lower_array_init (fc, e, expected);
  /* `[N]T[a, b]`: of its own type, whose length the values must have.  */
  if (e->type)
    {
      TypeRef *tr = counted_fixed_type (e->type, e);
      if (!tr)
	{
	  error_at (e->loc, "cannot infer the length of the fixed array");
	  return error_value ();
	}
      expected = fc.resolve (tr);
      if (is_error (expected))
	return error_value ();
      VType *ft = unalias (expected);
      if (ft->kind == TK_FIXED && (size_t) ft->len != e->args.size ())
	{
	  error_at (e->loc, "fixed array expects %wd value(s), but got %wu",
		    (HOST_WIDE_INT) ft->len, (unsigned HOST_WIDE_INT)
		    e->args.size ());
	  return error_value ();
	}
    }
  VType *ex = expected ? unalias (expected) : nullptr;
  /* An array for an option or a result is its payload, which the option
     or the result wraps.  */
  if (ex && (ex->kind == TK_OPTION || ex->kind == TK_RESULT))
    {
      expected = ex->elem;
      ex = unalias (ex->elem);
    }
  VType *et = nullptr;
  bool fixed = e->flag;
  /* Whether the fixed array that is expected has as many elements as the
     literal: if not, as with the official compiler, a literal without `!`
     is an array, which a cast takes the first elements of, with zeros past
     its end, and which does not pass as a fixed array elsewhere; and one
     with `!` is a fixed array of its own length.  */
  bool fixed_len = ex && ex->kind == TK_FIXED
		   && (size_t) ex->len == e->args.size ();
  if (ex && (ex->kind == TK_ARRAY || ex->kind == TK_FIXED))
    {
      et = ex->elem;
      if (ex->kind == TK_FIXED && (fixed_len || e->args.empty ()))
	fixed = true;
    }
  if (e->args.empty ())
    {
      if (!et)
	{
	  error_at (e->loc, "cannot infer the type of an empty array; use "
			    "%<[]Type{}%>");
	  return error_value ();
	}
      if (fixed)
	return zero_val (expected);
      return Value (build_constructor (gcc_array_type (), NULL),
		    ex == unalias (expected) ? expected : array_of (et));
    }
  /* Array update syntax: [...base, x].  */
  bool has_spread = false;
  for (auto *a : e->args)
    if (a->kind == E_SPREAD)
      has_spread = true;
  std::vector<Value> vals;
  for (size_t i = 0; i < e->args.size (); i++)
    {
      Expr *a = e->args[i];
      Value v;
      if (a->kind == E_SPREAD)
	v = lower_expr (fc, a->a, et ? array_of (et) : nullptr);
      else
	{
	  WholeValue whole (fc, et ? nullptr : a);
	  v = lower_expr (fc, a, et);
	}
      if (!v.ok ())
	return error_value ();
      /* As with the official compiler, the nested arrays of the elements
	 of a spread array are copies, as in a clone.  */
      if (a->kind == E_SPREAD && unalias (v.type)->kind == TK_ARRAY
	  && unalias (unalias (v.type)->elem)->kind == TK_ARRAY)
	v = clone_array_deep (v, unalias (v.type)->elem, v.type);
      if (!et)
	{
	  if (a->kind == E_SPREAD)
	    {
	      if (unalias (v.type)->kind == TK_ARRAY)
		et = unalias (v.type)->elem;
	    }
	  else
	    et = default_literal (v).type;
	  if (et && (et->kind == TK_NONE || et->kind == TK_VOID))
	    {
	      if (et->kind == TK_VOID)
		error_at (a->loc, "the elements of an array must have a "
				  "value");
	      else
		error_at (a->loc, "cannot infer the array element type");
	      return error_value ();
	    }
	}
      /* As with the official compiler, the elements are evaluated in
	 order.  */
      if (v.t && TREE_SIDE_EFFECTS (v.t) && !v.lvalue && !fc.discard)
	v.t = save_to_tmp (fc, v.t);
      /* A later element may change what this one is read from.  What an
	 interface refers to is no copy.  */
      else if (v.t && v.lvalue && et && unalias (et)->kind != TK_IFACE
	       && (unalias (et)->kind != TK_PTR
		   || unalias (v.type)->kind == TK_PTR)
	       && later_changes (e->args, i))
	{
	  v.t = read_now (fc, v.t);
	  v.lvalue = false;
	}
      vals.push_back (v);
    }
  if (!et)
    return error_value ();
  std::vector<tree> elems;
  for (size_t i = 0; i < vals.size (); i++)
    {
      if (e->args[i]->kind == E_SPREAD)
	continue;
      /* As with the official compiler, only the first element may be a
	 value of the type that the elements refer to, or of one that
	 implements the interface that they refer to through references
	 to references.  */
      VType *eu = unalias (et), *vu = unalias (vals[i].type);
      if (i > 0 && eu->kind == TK_PTR && vu->kind != TK_PTR
	  && vu->kind != TK_VOIDPTR && vu->kind != TK_NIL
	  && vu->kind != TK_INT_LIT && vu->kind != TK_IFACE)
	{
	  VType *pe = eu;
	  int depth = 0;
	  while (pe->kind == TK_PTR && pe->elem)
	    {
	      pe = unalias (pe->elem);
	      depth++;
	    }
	  if (pe == vu
	      || (pe->kind == TK_IFACE && depth >= 2
		  && type_implements (vu, pe)))
	    {
	      error_at (e->args[i]->loc, "cannot have non-pointer of type "
			"%qs in a pointer array of type %qs",
			vals[i].type->name.c_str (), et->name.c_str ());
	      return error_value ();
	    }
	}
      Value c = convert_to (fc, vals[i], et, e->args[i]->loc,
			    "array element");
      if (!c.ok ())
	return error_value ();
      vals[i] = c;
      elems.push_back (c.t);
    }
  if (fixed)
    {
      VType *ft = fixed_of (et, vals.size ());
      tree gt = gcc_type (ft);
      vec<constructor_elt, va_gc> *ce = NULL;
      for (size_t i = 0; i < elems.size (); i++)
	CONSTRUCTOR_APPEND_ELT (ce, size_int (i), elems[i]);
      tree c = build_constructor (gt, ce);
      bool all_const = true;
      for (tree x : elems)
	if (!TREE_CONSTANT (x))
	  all_const = false;
      TREE_CONSTANT (c) = all_const;
      return Value (c, fixed_len ? expected : ft);
    }
  VType *at = array_of (et);
  if (ex && ex->kind == TK_ARRAY && unalias (ex->elem) == unalias (et))
    at = expected;
  if (!has_spread)
    return make_array_from (fc, at, elems);
  /* Build incrementally.  */
  tree arr = fc.tmp (gcc_array_type ());
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (arr), arr,
		  build_constructor (gcc_array_type (), NULL)));
  v_mark_addressable (arr);
  for (size_t i = 0; i < vals.size (); i++)
    {
      Value av (arr, at);
      av.lvalue = true;
      av.is_mut = true;
      Value r = array_push (fc, av, vals[i], e->args[i]->loc,
			    e->args[i]->kind == E_SPREAD);
      if (r.t)
	fc.add (r.t);
    }
  return Value (arr, at);
}

/* ---------------------------------------------------------------------
   Maps.  */

Value
lower_map_lit (FnCtx &fc, Expr *e, VType *expected)
{
  VType *t = nullptr;
  /* A map for an option or a result is its payload, which the option or
     the result wraps.  */
  if (expected && (unalias (expected)->kind == TK_OPTION
		   || unalias (expected)->kind == TK_RESULT))
    expected = unalias (expected)->elem;
  if (e->type)
    t = fc.resolve (e->type);
  else if (expected && unalias (expected)->kind == TK_MAP)
    t = expected;
  if (t && is_error (t))
    return error_value ();
  VType *kt = t ? unalias (t)->elem : nullptr;
  VType *vt = t ? unalias (t)->elem2 : nullptr;
  std::vector<Value> keys, vals;
  for (size_t i = 0; i < e->args.size (); i++)
    {
      Value k = lower_expr (fc, e->args[i], kt);
      Value v = lower_expr (fc, e->rargs[i], vt);
      if (!k.ok () || !v.ok ())
	return error_value ();
      if (!kt)
	kt = default_literal (k).type;
      if (!vt)
	vt = default_literal (v).type;
      k = convert_to (fc, k, kt, e->args[i]->loc, "map key");
      v = convert_to (fc, v, vt, e->rargs[i]->loc, "map value");
      if (!k.ok () || !v.ok ())
	return error_value ();
      keys.push_back (k);
      vals.push_back (v);
    }
  if (!kt || !vt)
    {
      if (e->c)
	{
	  Value b = lower_expr (fc, e->c);
	  if (b.ok () && unalias (b.type)->kind == TK_MAP)
	    {
	      t = b.type;
	      kt = unalias (t)->elem;
	      vt = unalias (t)->elem2;
	    }
	}
      if (!kt || !vt)
	{
	  error_at (e->loc, "cannot infer the type of an empty map literal");
	  return error_value ();
	}
    }
  if (!t)
    t = map_of (kt, vt);
  tree m = fc.tmp (ptr_type_node);
  v_mark_addressable (m);
  int kis = unalias (kt)->kind == TK_STRING;
  if (e->c)
    {
      Value b = lower_expr (fc, e->c, t);
      b = convert_to (fc, b, t, e->c->loc);
      if (!b.ok ())
	return error_value ();
      fc.add (build2 (MODIFY_EXPR, ptr_type_node, m,
		      build_call_n (rt ("__v_map_clone"), 1, b.t)));
    }
  else
    fc.add (build2 (MODIFY_EXPR, ptr_type_node, m,
		    build_call_n (rt ("__v_map_new"), 3, elem_size_tree (kt),
				  elem_size_tree (vt),
				  build_int_cst (integer_type_node, kis))));
  for (size_t i = 0; i < keys.size (); i++)
    {
      tree kp = map_key_ptr (fc, keys[i], kt);
      tree vtmp = fc.tmp (gcc_type (vt));
      v_mark_addressable (vtmp);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (vtmp), vtmp, vals[i].t));
      fc.add (build_call_n (rt ("__v_map_set"), 6,
			    build_fold_addr_expr (m), kp,
			    build_fold_addr_expr (vtmp), elem_size_tree (kt),
			    elem_size_tree (vt),
			    build_int_cst (integer_type_node, kis)));
    }
  return Value (m, t);
}

/* ---------------------------------------------------------------------
   Anonymous functions and closures.  */

static int closure_counter;

struct CaptureInfo
{
  std::string name;
  VType *type;
  bool is_mut;
  /* The field holds a reference to the variable's value: that of a
     `mut` parameter, as V's documentation has it.  */
  bool by_ref;
  /* With by_ref, the variable is a fixed array of the function, which the
     official compiler has a `mut` capture share.  */
  bool shares = false;
  /* The field holds the shared object of a shared variable.  */
  bool is_shared = false;
  /* With is_shared, the closure refers to the value of the shared object
     without locking it, as the official compiler does for a plain
     capture of a shared variable.  */
  bool shared_view = false;
  /* The closure has an atomic copy of the field per call.  */
  bool is_atomic = false;
  int elem_ref = 0;	/* See LocalVar.  */
  tree field;
};

/* Whether a closure captures LV by reference: a `mut` parameter or
   receiver, or such a capture of an enclosing closure.  */

static bool
captures_by_ref (LocalVar *lv)
{
  return lv->is_ref && ((lv->is_param && lv->is_mut) || lv->captured_ref);
}

static void
emit_closure_body (FnDecl *fd, tree fndecl, Module *mod, FileUnit *file,
		   std::map<std::string, VType *> subst,
		   std::vector<VType *> ptypes, VType *ret,
		   std::vector<CaptureInfo> caps, tree env_type,
		   std::vector<std::string> pnames, Expr *lambda_body,
		   int unsafe_depth, bool unsafe_fn,
		   std::map<std::string, LocalVar *> outer,
		   std::vector<bool> pmut, std::vector<bool> plocal_mut,
		   std::map<std::string, FnCtx::ComptimeBinding> ct,
		   std::map<std::string, VType *> local_types,
		   FnInfo *enclosing_fn)
{
  FnCtx fc;
  fc.enclosing_fn = enclosing_fn;
  fc.ct = ct;
  fc.local_types = local_types;
  fc.mod = mod;
  fc.file = file;
  fc.subst = subst;
  fc.fndecl = fndecl;
  fc.ret = ret;
  fc.unsafe_depth = unsafe_depth;
  fc.unsafe_fn = unsafe_fn;
  fc.outer_locals = outer;
  fc.body = fd ? fd->body : nullptr;
  current_function_decl = fndecl;
  allocate_struct_function (fndecl, false);
  fc.push_scope ();
  fc.push_stmts ();
  tree parms = NULL_TREE;
  tree *pp = &parms;
  tree argt = TYPE_ARG_TYPES (TREE_TYPE (fndecl));
  for (size_t i = 0; i < ptypes.size (); i++)
    {
      tree type = TREE_VALUE (argt);
      argt = TREE_CHAIN (argt);
      const std::string &n = pnames[i];
      tree p = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			   n.empty () || n == "_" ? NULL_TREE
			   : get_identifier (n.c_str ()), type);
      DECL_ARG_TYPE (p) = type;
      DECL_CONTEXT (p) = fndecl;
      TREE_USED (p) = 1;
      *pp = p;
      pp = &DECL_CHAIN (p);
      if (n.empty () || n == "_")
	continue;
      bool is_mut = fd ? i < fd->sig.params.size () && fd->sig.params[i].is_mut
		       : i < pmut.size () && pmut[i];
      location_t ploc = fd && i < fd->sig.params.size ()
			? fd->sig.params[i].loc : UNKNOWN_LOCATION;
      /* A shared parameter is the shared block of the argument, which
	 lock blocks lock as that of a shared variable.  */
      if (unalias (ptypes[i])->kind == TK_SHARED && unalias (ptypes[i])->elem)
	{
	  LocalVar *lv = fc.declare (n, unalias (ptypes[i])->elem, p, true,
				     ploc);
	  lv->is_shared = true;
	  lv->is_param = true;
	  continue;
	}
      /* `|mut x|` makes a lambda's own copy mutable.  */
      bool local_mut = i < plocal_mut.size () && plocal_mut[i];
      LocalVar *lv = fc.declare (n, ptypes[i], p, is_mut || local_mut, ploc);
      lv->is_param = true;
      if (is_mut)
	{
	  lv->is_ref = true;
	  lv->is_mut_param = true;
	  lv->opt_ref = mut_opt_param_p (ptypes[i]);
	}
      /* An immutable reference parameter of a function literal compares
	 by address, as that of a function does, but for one of a generic
	 type that a reference instantiates.  */
      TypeRef *ptr_ = fd && i < fd->sig.params.size ()
		      ? fd->sig.params[i].type : nullptr;
      lv->ref_param = fd && !is_mut && ptypes[i]
		      && unalias (ptypes[i])->kind == TK_PTR
		      && !(ptr_ && ptr_->kind == TR_NAME && ptr_->mod.empty ()
			   && fc.subst.count (ptr_->name));
    }
  DECL_ARGUMENTS (fndecl) = parms;
  if (env_type)
    {
      tree ept = build_pointer_type (env_type);
      tree chain = build_decl (UNKNOWN_LOCATION, PARM_DECL,
			       get_identifier ("$closure"), ept);
      DECL_ARG_TYPE (chain) = ept;
      DECL_CONTEXT (chain) = fndecl;
      DECL_ARTIFICIAL (chain) = 1;
      DECL_IGNORED_P (chain) = 1;
      TREE_READONLY (chain) = 1;
      TREE_USED (chain) = 1;
      DECL_STRUCT_FUNCTION (fndecl)->static_chain_decl = chain;
      DECL_STATIC_CHAIN (fndecl) = 1;
      tree env = build_simple_mem_ref (chain);
      for (auto &c : caps)
	{
	  tree ref = build3 (COMPONENT_REF, TREE_TYPE (c.field), env, c.field,
			     NULL_TREE);
	  tree p;
	  if (c.shared_view)
	    {
	      /* The value of the shared object.  */
	      tree blk = build_simple_mem_ref (ref);
	      p = fc.make_var (build_pointer_type
			       (TREE_TYPE (component (blk, "val"))), nullptr);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p,
			      build_fold_addr_expr (component (blk, "val"))));
	      LocalVar *lv = fc.declare (c.name, c.type, p, false,
					 UNKNOWN_LOCATION);
	      lv->is_ref = true;
	      lv->captured = true;
	      continue;
	    }
	  if (c.is_shared || c.is_atomic)
	    {
	      /* The shared object, or the atomic copy of this call.  */
	      p = fc.make_var (TREE_TYPE (c.field), nullptr);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p, ref));
	      LocalVar *lv = fc.declare (c.name, c.type, p, true,
					 UNKNOWN_LOCATION);
	      lv->captured = true;
	      if (c.is_shared)
		lv->is_shared = true;
	      else
		{
		  lv->is_atomic = true;
		  mark_atomic_decl (p, false);
		}
	      auto o = outer.find (c.name);
	      if (o != outer.end ())
		lv->loc = o->second->loc;
	      continue;
	    }
	  if (c.by_ref)
	    {
	      /* The reference itself.  */
	      p = fc.make_var (TREE_TYPE (c.field), nullptr);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p, ref));
	    }
	  else
	    {
	      p = fc.make_var (build_pointer_type (TREE_TYPE (c.field)),
			       nullptr);
	      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (p), p,
			      build_fold_addr_expr (ref)));
	    }
	  LocalVar *lv = fc.declare (c.name, c.type, p, c.is_mut,
				     UNKNOWN_LOCATION);
	  lv->is_ref = true;
	  lv->captured = true;
	  lv->captured_ref = c.by_ref && !c.shares;
	  lv->elem_ref = c.elem_ref;
	  auto o = outer.find (c.name);
	  if (o != outer.end ())
	    {
	      lv->loc = o->second->loc;
	      lv->ref_param = o->second->ref_param;
	      lv->opt_ref = c.by_ref && o->second->opt_ref;
	    }
	}
    }
  /* Its locals whose address escapes live on the heap, as those of a
     function do.  */
  HeapLocalsState *heap_locals = begin_closure_heap_locals (fd, mod, ptypes);
  fc.push_scope ();
  if (lambda_body)
    {
      Value v = lower_expr (fc, lambda_body, ret);
      if (v.ok ())
	{
	  if (ret && ret->kind != TK_VOID)
	    {
	      v = convert_to (fc, v, ret, lambda_body->loc);
	      if (v.ok ())
		fc.add (build_return (fc, v.t));
	    }
	  else
	    fc.add (v.t);
	}
    }
  else
    {
      fc.fn_body_stmts = &fd->body->stmts;
      fc.has_fn_defers = registers_fn_defers (fd->body);
      begin_recover (fc, fd->body);
      lower_stmts (fc, fd->body->stmts, 0);
      check_missing_return (fc, fd, ret, true);
      /* `fn () ! { ... }` may fall off its end: success.  */
      VType *ur = ret ? unalias (ret) : nullptr;
      if (ur && (ur->kind == TK_OPTION || ur->kind == TK_RESULT)
	  && unalias (ur->elem)->kind == TK_VOID)
	{
	  Value ok = wrap_option (fc, Value (NULL_TREE, bt.void_), ret,
				  UNKNOWN_LOCATION);
	  fc.add (build_return (fc, ok.t));
	}
    }
  fc.pop_scope ();
  end_closure_heap_locals (heap_locals);
  tree body = finish_fn_defers (fc, fc.pop_stmts ());
  body = finish_recover (fc, body, ret);
  finish_function (fndecl, body, fc.vars);
}

static Value
make_closure (FnCtx &fc, FnDecl *fd, std::vector<VType *> ptypes,
	      std::vector<bool> pmut, VType *ret,
	      std::vector<std::string> pnames,
	      std::vector<Capture> captures, Expr *lambda_body,
	      location_t loc, std::vector<bool> plocal_mut = {})
{
  /* Where the thunk of the closure is to be kept (see closure_sites).  */
  tree out = fc.closure_out;
  fc.closure_out = NULL_TREE;
  VType *ft = fn_type (ptypes, pmut, ret, false, false);
  tree fntype = TREE_TYPE (gcc_type (ft));
  std::string base = fc.fn ? fc.fn->symbol : (fc.mod ? fc.mod->cprefix
					       : std::string ("v"));
  std::string name = base + "__anon_fn_" + std::to_string (++closure_counter);
  tree decl = new_function (name, fntype, false, false);
  DECL_SOURCE_LOCATION (decl) = loc;
  if (ft->param_names.empty () && fd)
    ft->param_names = pnames;
  /* The variables of `$for` loops, which are known at compile time and
     take no room in the closure: those that it captures, or those that a
     lambda, which captures what it names, may.  */
  std::map<std::string, FnCtx::ComptimeBinding> cts;
  std::map<std::string, VType *> ct_types;
  auto capture_ct = [&] (const std::string &n) {
    FnCtx::ComptimeBinding b = fc.ct[n];
    b.depth = 0;
    if (b.attr)
      b.attr = new Attr (*b.attr);
    cts[n] = b;
    if (fc.local_types.count (n))
      ct_types[n] = fc.local_types[n];
  };
  if (lambda_body)
    for (auto &c : fc.ct)
      capture_ct (c.first);
  std::vector<CaptureInfo> caps;
  tree env_type = NULL_TREE;
  if (!captures.empty ())
    {
      env_type = make_node (RECORD_TYPE);
      tree fields = NULL_TREE;
      tree *fp = &fields;
      for (auto &c : captures)
	{
	  LocalVar *lv = fc.lookup_var (c.name);
	  if (!lv && fc.ct.count (c.name))
	    {
	      capture_ct (c.name);
	      continue;
	    }
	  if (!lv)
	    {
	      error_at (c.loc, "captured variable %qs is not defined",
			c.name.c_str ());
	      continue;
	    }
	  if (is_error (lv->type))
	    continue;
	  /* As with the official compiler: the copy that the closure may change
	     shares what it refers to with the variable.  */
	  if (c.is_mut && !lambda_body && !lv->is_mut && !lv->is_shared
	      && !translated_code (fc))
	    error_at (c.loc, "the original %qs is immutable, declare it with "
		      "%<mut%> to capture it as mutable", c.name.c_str ());
	  CaptureInfo ci;
	  ci.name = c.name;
	  ci.type = lv->type;
	  ci.is_mut = c.is_mut;
	  ci.elem_ref = lv->elem_ref;
	  /* As with the official compiler, a dynamic array or a reference
	     that a `mut` parameter refers to is captured without `mut` as a
	     copy of its header or of the reference, which later changes to
	     the caller's variable do not change.  */
	  ci.by_ref = captures_by_ref (lv)
		      && (c.is_mut || (unalias (lv->type)->kind != TK_ARRAY
				       && unalias (lv->type)->kind != TK_PTR));
	  /* V's documentation has closures copy what they capture, but the
	     official compiler has them share fixed arrays with `mut`.  */
	  if (flag_v_issue_compatible && c.is_mut && !ci.by_ref
	      && lv->is_ref && !lv->is_shared
	      && unalias (lv->type)->kind == TK_FIXED)
	    ci.by_ref = ci.shares = true;
	  /* A variable that a smart cast narrows is captured as it narrows
	     it, as with the official compiler.  */
	  if (!ci.by_ref && !lv->is_shared && fc.find_cast (c.name)
	      && !fc.find_cast (c.name)->weak
	      && !fc.find_cast (c.name)->weakened)
	    {
	      Expr *id = new_expr (E_IDENT, c.loc);
	      id->name = c.name;
	      fc.push_stmts ();
	      bool saved = fc.discard;
	      fc.discard = true;
	      Value nv = lower_expr (fc, id);
	      fc.discard = saved;
	      fc.pop_stmts ();
	      if (nv.ok ())
		ci.type = nv.type;
	    }
	  /* `shared x` of a shared variable: the closure shares its object,
	     which it locks as the function does.  The official compiler
	     also takes a plain `x` of one, which refers to its value without
	     locking it.  `atomic x`: as with the official compiler, a copy
	     of x that is atomic, and that each call starts from.  */
	  if (lv->is_shared)
	    {
	      if (c.is_mut || c.is_atomic)
		{
		  error_at (c.loc, "shared variable %qs is captured with "
			    "%<shared%>", c.name.c_str ());
		  continue;
		}
	      if (!c.is_shared
		  && stricter_rule (c.loc, Upstream::none,
				    "shared variable %qs is captured with "
				    "%<shared%>", c.name.c_str ()))
		continue;
	      ci.is_shared = true;
	      ci.shared_view = !c.is_shared;
	      ci.by_ref = false;
	    }
	  else if (c.is_shared
		   && stricter_rule (c.loc, Upstream::none,
				     "%qs is not a shared variable",
				     c.name.c_str ()))
	    continue;
	  if (c.is_atomic)
	    {
	      if (atomic_type_ok (lv->type))
		ci.is_atomic = true;
	      else
		stricter_rule (c.loc, Upstream::none,
			       "an atomic value is a number, a %<bool%>, an "
			       "%<enum%>, a pointer or a function of at most "
			       "8 bytes");
	    }
	  tree f = build_decl (loc, FIELD_DECL,
			       get_identifier (c.name.c_str ()),
			       ci.by_ref || ci.is_shared
			       ? TREE_TYPE (lv->decl) : gcc_type (ci.type));
	  DECL_CONTEXT (f) = env_type;
	  *fp = f;
	  fp = &DECL_CHAIN (f);
	  ci.field = f;
	  caps.push_back (ci);
	}
      TYPE_FIELDS (env_type) = fields;
      layout_type (env_type);
      if (!fields)
	env_type = NULL_TREE;
    }
  Module *mod = fc.mod;
  FileUnit *file = fc.file;
  std::map<std::string, VType *> subst = fc.subst;
  int ud = fc.unsafe_depth;
  bool uf = fc.unsafe_fn;
  std::map<std::string, LocalVar *> outer = visible_locals (fc);
  FnInfo *around = fc.fn ? fc.fn : fc.enclosing_fn;
  bool check_only = fc.check_only;
  queue_job ([=] () {
    if (check_only)
      return;
    emit_closure_body (fd, decl, mod, file, subst, ptypes, ret, caps,
		       env_type, pnames, lambda_body, ud, uf, outer, pmut,
		       plocal_mut, cts, ct_types, around);
  });
  tree fnaddr = build_fold_addr_expr (decl);
  if (!env_type)
    return Value (fold_convert (gcc_type (ft), fnaddr), ft);
  /* Allocate and fill the environment.  */
  tree ept = build_pointer_type (env_type);
  tree env = fc.tmp (ept);
  fc.add (build2 (MODIFY_EXPR, ept, env,
		  fold_convert (ept, build_alloc (TYPE_SIZE_UNIT (env_type)))));
  /* The capture of the variable that the closure is assigned to, which
     is the closure itself (see self_capture).  */
  tree self_field = NULL_TREE;
  std::string self = fc.self_capture;
  fc.self_capture.clear ();
  for (auto &c : caps)
    {
      if (!self.empty () && c.name == self && !c.by_ref && !c.is_shared
	  && unalias (c.type)->kind == TK_FN)
	{
	  self_field = c.field;
	  continue;
	}
      LocalVar *lv = fc.lookup_var (c.name);
      Value v;
      if (c.by_ref)
	v = Value (lv->decl, ptr_to (lv->type));
      else if (c.is_shared)
	v = Value (lv->decl, lv->type);
      else if (c.type != lv->type)
	{
	  /* As it narrows it.  */
	  Expr *id = new_expr (E_IDENT, loc);
	  id->name = c.name;
	  v = lower_expr (fc, id);
	  if (!v.ok ())
	    continue;
	}
      else if (lv->opt_ref)
	v = mut_opt_read (fc, lv->decl, lv->type);
      else if (lv->is_ref)
	v = Value (build_simple_mem_ref (lv->decl), lv->type);
      else
	v = Value (lv->decl, lv->type);
      lv->used = true;
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (c.field),
		      build3 (COMPONENT_REF, TREE_TYPE (c.field),
			      build_simple_mem_ref (env), c.field, NULL_TREE),
		      v.t));
    }
  Value clo (closure_tramp (fc, fnaddr, env, ft), ft);
  if (out)
    {
      clo.t = save_to_tmp (fc, clo.t);
      fc.add (build2 (MODIFY_EXPR, ptr_type_node, out,
		      fold_convert (ptr_type_node, clo.t)));
    }
  if (self_field)
    {
      clo.t = save_to_tmp (fc, clo.t);
      fc.add (build2 (MODIFY_EXPR, TREE_TYPE (self_field),
		      build3 (COMPONENT_REF, TREE_TYPE (self_field),
			      build_simple_mem_ref (env), self_field,
			      NULL_TREE),
		      fold_convert (TREE_TYPE (self_field), clo.t)));
    }
  return clo;
}

/* The method NAME of OBJ as a value, of parameters PS (PM: mut), result
   RET and VARIADIC, as with the official V compiler: a closure over a
   copy of the receiver, which a `mut` method (MUT_RECV) changes, or with
   BY_REF, over a reference to it, as `|args| recv.name(args)`.  */

Value
bound_method_closure (FnCtx &fc, Value obj, const std::string &name,
		      const std::vector<VType *> &ps,
		      const std::vector<bool> &pm, VType *ret, bool variadic,
		      bool by_ref, bool mut_recv, location_t loc)
{
  static int counter;
  std::string recv = "$bound" + std::to_string (++counter);
  Value v = obj;
  /* Not to what may be replaced by a value of another type.  */
  if (obj.held_in && !flag_v_issue_compatible && fc.unsafe_depth == 0)
    by_ref = false;
  if (by_ref && unalias (obj.type)->kind != TK_PTR)
    v = Value (addr_of (fc, obj), ptr_to (obj.type));
  tree var = fc.make_var (gcc_type (v.type), nullptr);
  fc.add (build2 (MODIFY_EXPR, TREE_TYPE (var), var, v.t));
  fc.declare (recv, v.type, var, mut_recv, UNKNOWN_LOCATION)->implicit = true;
  Expr *r = new Expr ();
  r->kind = E_IDENT;
  r->name = recv;
  r->loc = loc;
  Expr *sel = new Expr ();
  sel->kind = E_SELECTOR;
  sel->a = r;
  sel->name = name;
  sel->loc = loc;
  Expr *call = new Expr ();
  call->kind = E_CALL;
  call->a = sel;
  call->loc = loc;
  std::vector<std::string> pnames;
  for (size_t i = 0; i < ps.size (); i++)
    {
      std::string pn = "$p" + std::to_string (i);
      pnames.push_back (pn);
      Expr *arg = new Expr ();
      arg->kind = E_IDENT;
      arg->name = pn;
      arg->loc = loc;
      arg->is_mut = i < pm.size () && pm[i];
      if (variadic && i + 1 == ps.size ())
	{
	  Expr *sp = new Expr ();
	  sp->kind = E_SPREAD;
	  sp->a = arg;
	  sp->loc = loc;
	  arg = sp;
	}
      call->args.push_back (arg);
    }
  Capture c;
  c.name = recv;
  c.is_mut = mut_recv;
  c.loc = loc;
  std::vector<Capture> caps (1, c);
  return make_closure (fc, nullptr, ps, pm, ret, pnames, caps, call, loc);
}

/* The types that the type parameters of the function literal FD stand
   for: those that make it the function type EXPECTED, as for the
   parameters of a lambda, or else those of the type parameters of the
   generic function it is written in, which it names again.  */

bool
bind_fn_lit_generics (FnCtx &fc, FnDecl *fd, VType *expected, location_t loc,
		      std::map<std::string, VType *> &out)
{
  std::map<std::string, VType *> saved = fc.subst;
  VType *fe = expected ? unalias (expected) : nullptr;
  if (fe && fe->kind == TK_FN)
    {
      for (auto &g : fd->generic_params)
	fc.subst[g] = generic_param_type (g);
      std::vector<VType *> ps;
      std::vector<bool> pm;
      for (auto &p : fd->sig.params)
	{
	  VType *t = fc.resolve (p.type);
	  ps.push_back (p.is_shared && !is_error (t) ? shared_of (t) : t);
	  pm.push_back (p.is_mut);
	}
      VType *r = fd->sig.ret ? fc.resolve (fd->sig.ret) : bt.void_;
      fc.subst = saved;
      unify (fn_type (ps, pm, r, false, false), fe, out);
      /* What only the unsettled type parameters of a generic callee
	 stand for is not known yet.  */
      for (auto it = out.begin (); it != out.end ();)
	if (type_has_generic (it->second))
	  it = out.erase (it);
	else
	  ++it;
    }
  /* A generic function type, such as Conv[int] of `type Conv[T] =
     fn (string) T`, gives its type arguments to the type parameters of
     the same names.  */
  for (VType *t = expected; t && t->kind == TK_ALIAS; t = t->elem)
    if (t->generic_of)
      for (size_t i = 0; i < t->generic_of->generic_params.size ()
			 && i < t->elems.size (); i++)
	if (!out.count (t->generic_of->generic_params[i]))
	  for (auto &g : fd->generic_params)
	    if (g == t->generic_of->generic_params[i])
	      out[g] = t->elems[i];
  bool ok = true;
  for (auto &g : fd->generic_params)
    {
      if (out.count (g))
	continue;
      auto it = saved.find (g);
      if (it != saved.end ())
	out[g] = it->second;
      else
	{
	  error_at (loc, "cannot infer the generic parameter %qs of the "
			 "anonymous function", g.c_str ());
	  ok = false;
	}
    }
  return ok;
}

/* Whether T names a type parameter that SUBST replaces, and which.  */

static const std::string *
names_type_param (TypeRef *t, const std::map<std::string, VType *> &subst)
{
  if (!t)
    return nullptr;
  if (t->kind == TR_NAME && t->mod.empty ())
    {
      auto it = subst.find (t->name);
      if (it != subst.end ())
	return &it->first;
    }
  for (TypeRef *a : t->args)
    if (const std::string *n = names_type_param (a, subst))
      return n;
  if (t->sig)
    {
      for (auto &p : t->sig->params)
	if (const std::string *n = names_type_param (p.type, subst))
	  return n;
      if (const std::string *n = names_type_param (t->sig->ret, subst))
	return n;
    }
  if (const std::string *n = names_type_param (t->elem, subst))
    return n;
  return names_type_param (t->elem2, subst);
}

/* As the official V compiler, refuse that the function literal FD, which
   has no type parameters, captures a parameter of the generic function it
   is written in whose type names one of those of that function.  */

static void
check_generic_captures (FnCtx &fc, FnDecl *fd)
{
  if (fc.subst.empty () || !fc.fn || !fc.fn->decl)
    return;
  FnDecl *outer = fc.fn->decl;
  for (auto &c : fd->captures)
    {
      LocalVar *lv = fc.lookup_var (c.name);
      if (!lv || lv->captured)
	continue;
      TypeRef *t = nullptr;
      if (outer->is_method && outer->receiver.name == c.name)
	t = outer->receiver.type;
      for (auto &p : outer->sig.params)
	if (p.name == c.name)
	  t = p.type;
      if (const std::string *n = names_type_param (t, fc.subst))
	{
	  error_at (c.loc, "the type of %qs depends on %qs, which the "
			   "function literal has to name after its captures, "
			   "as in %<[%s] [%s]%>",
		    c.name.c_str (), n->c_str (), c.name.c_str (),
		    n->c_str ());
	  return;
	}
    }
}

static Value lower_fn_lit_1 (FnCtx &, Expr *, VType *);
static Value lower_fn_lit_0 (FnCtx &, Expr *, VType *);

/* A function literal, whose closure is kept where E is one of
   CLOSURE_SITES.  */

Value
lower_fn_lit (FnCtx &fc, Expr *e, VType *expected)
{
  auto site = fc.closure_sites.find (e);
  fc.closure_out = site != fc.closure_sites.end () ? site->second
		   : NULL_TREE;
  Value v = lower_fn_lit_0 (fc, e, expected);
  fc.closure_out = NULL_TREE;
  return v;
}

static Value
lower_fn_lit_0 (FnCtx &fc, Expr *e, VType *expected)
{
  FnDecl *fd = e->fn;
  if (!fd->generic_params.empty ())
    {
      std::map<std::string, VType *> binds;
      if (!bind_fn_lit_generics (fc, fd, expected, e->loc, binds))
	return error_value ();
      std::map<std::string, VType *> saved = fc.subst;
      for (auto &b : binds)
	fc.subst[b.first] = b.second;
      std::vector<std::string> gp;
      gp.swap (fd->generic_params);
      Value v = lower_fn_lit_1 (fc, e, expected);
      fd->generic_params.swap (gp);
      fc.subst = saved;
      return v;
    }
  check_generic_captures (fc, fd);
  /* As with the official compiler, a `mut` capture counts as a call that is
     given the variable, as it may share what is in it.  */
  for (auto &c : fd->captures)
    if (c.is_mut)
      {
	Expr cx;
	cx.kind = E_IDENT;
	cx.name = c.name;
	invalidate_casts (fc, &cx, false);
      }
  return lower_fn_lit_1 (fc, e, expected);
}

/* Likewise, with the type parameters of the literal bound.  */

static Value
lower_fn_lit_1 (FnCtx &fc, Expr *e, VType *expected)
{
  FnDecl *fd = e->fn;
  std::vector<VType *> ptypes;
  std::vector<bool> pmut;
  std::vector<std::string> pnames;
  for (auto &p : fd->sig.params)
    {
      VType *t = fc.resolve (p.type);
      if (p.is_variadic)
	t = array_of (t);
      /* A shared parameter takes the shared block of the argument.  */
      if (p.is_shared && refuse_shared_reference (t, p.loc))
	t = bt.err;
      if (p.is_shared && t && !is_error (t))
	t = shared_of (t);
      ptypes.push_back (t);
      pmut.push_back (p.is_mut);
      pnames.push_back (p.name);
      check_shadowing (fc, p.name, p.loc, ShadowKind::lambda, t);
      if (!fc.discard)
	check_parameter_name (fc.file, p.name, p.loc);
    }
  /* `typeof(x)` in the result type names the type of the parameter X,
     as with the official compiler, rather than that of an X outside.  */
  std::function<bool (TypeRef *)> has_typeof = [&] (TypeRef *t) {
    if (!t)
      return false;
    if (t->kind == TR_TYPEOF)
      return true;
    for (TypeRef *a : t->args)
      if (has_typeof (a))
	return true;
    return has_typeof (t->elem) || has_typeof (t->elem2);
  };
  bool param_scope = fd->sig.ret && has_typeof (fd->sig.ret);
  if (param_scope)
    {
      fc.push_scope ();
      for (size_t i = 0; i < ptypes.size (); i++)
	if (ptypes[i] && !is_error (ptypes[i]))
	  fc.declare (pnames[i], ptypes[i],
		      build_decl (fd->sig.params[i].loc, VAR_DECL, NULL_TREE,
				  gcc_type (ptypes[i])),
		      pmut[i], fd->sig.params[i].loc);
    }
  VType *ret = fd->sig.ret ? fc.resolve (fd->sig.ret) : bt.void_;
  if (param_scope)
    fc.pop_scope ();
  /* As with the official compiler, a literal without a result where a
     function of a result without a payload is expected, `fn (...) !`,
     is one, which succeeds when it returns.  */
  if (!fd->sig.ret && expected && unalias (expected)->kind == TK_FN)
    if (VType *er = unalias (expected)->ret)
      if (unalias (er)->kind == TK_RESULT
	  && (!unalias (er)->elem || unalias (er)->elem->kind == TK_VOID))
	ret = er;
  /* As with the official compiler, a function literal given as an
     argument where a function of more parameters is expected may leave
     out the last ones, which it then takes and ignores.  */
  VType *ex = expected && fc.fn_lit_arg ? unalias (expected) : nullptr;
  fc.fn_lit_arg = false;
  if (ex && ex->kind == TK_FN && !ex->variadic && !ex->c_variadic
      && ex->params.size () > ptypes.size ()
      && (fd->sig.params.empty () || !fd->sig.params.back ().is_variadic)
      && ex->ret && unalias (ex->ret) == unalias (ret))
    {
      bool prefix = true;
      for (size_t i = 0; i < ptypes.size (); i++)
	if (unalias (ptypes[i]) != unalias (ex->params[i])
	    || pmut[i] != (i < ex->param_mut.size () && ex->param_mut[i]))
	  prefix = false;
      if (prefix)
	for (size_t i = ptypes.size (); i < ex->params.size (); i++)
	  {
	    ptypes.push_back (ex->params[i]);
	    pmut.push_back (i < ex->param_mut.size () && ex->param_mut[i]);
	    pnames.push_back ("_");
	  }
    }
  return make_closure (fc, fd, ptypes, pmut, ret, pnames, fd->captures,
		       nullptr, e->loc);
}

static void lambda_captures_block (FnCtx &fc, Block *b,
				   std::vector<std::string> params,
				   std::vector<Capture> &out);

/* Collect identifiers used in E that are local variables of FC.  */

void
lambda_captures (FnCtx &fc, Expr *e, const std::vector<std::string> &params,
		 std::vector<Capture> &out)
{
  if (!e)
    return;
  if (e->kind == E_IDENT)
    {
      for (auto &p : params)
	if (p == e->name)
	  return;
      for (auto &c : out)
	if (c.name == e->name)
	  return;
      if (fc.lookup_var (e->name))
	{
	  Capture c;
	  c.name = e->name;
	  c.loc = e->loc;
	  out.push_back (c);
	}
      return;
    }
  lambda_captures (fc, e->a, params, out);
  lambda_captures (fc, e->b, params, out);
  lambda_captures (fc, e->c, params, out);
  for (auto *x : e->args)
    lambda_captures (fc, x, params, out);
  for (auto *x : e->rargs)
    lambda_captures (fc, x, params, out);
  /* The branches of an if or a match, whose own variables it does not
     capture.  */
  for (auto &br : e->ifs)
    {
      lambda_captures (fc, br.cond, params, out);
      std::vector<std::string> inner = params;
      for (auto &g : br.guard_vars)
	inner.push_back (g);
      lambda_captures_block (fc, br.body, inner, out);
    }
  for (auto &mb : e->matches)
    {
      for (auto *p : mb.patterns)
	lambda_captures (fc, p, params, out);
      lambda_captures_block (fc, mb.body, params, out);
    }
  lambda_captures_block (fc, e->block, params, out);
}

static void
lambda_captures_block (FnCtx &fc, Block *b, std::vector<std::string> params,
		       std::vector<Capture> &out)
{
  if (!b)
    return;
  for (Stmt *s : b->stmts)
    {
      if (!s)
	continue;
      for (auto *x : s->rhs)
	lambda_captures (fc, x, params, out);
      lambda_captures (fc, s->expr, params, out);
      lambda_captures (fc, s->msg, params, out);
      if (s->kind == S_DECL)
	for (auto *x : s->lhs)
	  if (x && x->kind == E_IDENT)
	    params.push_back (x->name);
      if (s->kind != S_DECL)
	for (auto *x : s->lhs)
	  lambda_captures (fc, x, params, out);
      lambda_captures_block (fc, s->body, params, out);
    }
}

Value
lower_lambda_as_fn (FnCtx &fc, Expr *e, VType *fn_t)
{
  /* As with the official compiler, a lambda may leave out the last
     parameters, which it then takes and ignores.  */
  if (e->names.size () < fn_t->params.size ())
    {
      Expr *full = new Expr (*e);
      while (full->names.size () < fn_t->params.size ())
	{
	  full->names.push_back ("_");
	  if (!full->names_mut.empty ())
	    full->names_mut.push_back (false);
	}
      e = full;
    }
  if (e->names.size () != fn_t->params.size ())
    {
      error_at (e->loc, "the lambda has %u parameters, but %u are expected",
		(unsigned) e->names.size (), (unsigned) fn_t->params.size ());
      return error_value ();
    }
  for (size_t i = 0; i < e->names.size (); i++)
    check_shadowing (fc, e->names[i], e->loc, ShadowKind::lambda,
		     fn_t->params[i]);
  std::vector<Capture> caps;
  lambda_captures (fc, e->a, e->names, caps);
  return make_closure (fc, nullptr, fn_t->params, fn_t->param_mut,
		       fn_t->ret, e->names, caps, e->a, e->loc, e->names_mut);
}

} // namespace vfe
