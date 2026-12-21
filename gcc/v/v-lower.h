/* v-lower.h -- Internal interface of the V lowering to GENERIC.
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

#ifndef GCC_V_LOWER_H
#define GCC_V_LOWER_H

#include "v-frontend.h"

namespace vfe {

/* A lowered expression.  */
struct Value
{
  tree t = NULL_TREE;
  VType *type = nullptr;
  bool lvalue = false;		/* T designates addressable storage.  */
  bool is_mut = false;		/* ... which may be modified.  */
  bool noreturn = false;	/* Evaluation never completes.  */
  /* A mut parameter, receiver or loop variable, or an interface smartcast
     to its concrete type, which refers to a value elsewhere.  */
  bool mut_ref = false;
  /* When issue-compatible, the method table of the interface that a smart cast or
     a cast took the value from, which says whether it was made of a
     reference.  */
  tree held_itab = NULL_TREE;
  /* A literal 0 outside unsafe code, which does not become a null
     reference.  */
  bool null_const = false;
  /* The value of an `unsafe { ... }` expression.  */
  bool unsafe_value = false;
  /* An immutable reference parameter or receiver (see LocalVar).  */
  bool ref_param = false;
  /* A field that cannot be modified, of the struct IMM_OWNER, which may
     be.  */
  const FieldInfo *imm_field = nullptr;
  /* The receiver of a method that a reflection loop gives.  */
  bool reflected = false;
  VType *imm_owner = nullptr;
  /* A field of an array, which only unsafe code may modify.  */
  bool array_field = false;
  /* A member of a union.  */
  bool union_member = false;
  /* What field_access found through a member of a union, which only unsafe
     code reads: 1 in the union itself, 2 behind a reference in it.  See
     union_read_ok, which clears it.  */
  unsigned char through_union = 0;
  /* The payload of a sum type that may be modified, or a part of it,
     which a variant assigned to the sum would replace.  */
  bool sum_payload = false;
  /* What says that a sum or an option still holds the value that this place
     is in: a list of the places of their tags, and what these are then, the
     innermost first.  For a field that all variants of a sum have, it is
     the address of that of the variant held, and what that was.  */
  tree held_in = NULL_TREE;
  /* The expression that lower_expr lowered to this value.  */
  Expr *src = nullptr;
  /* For the option that a `mut a ?T` parameter is, the address of what it
     points to (see gcc_mut_opt_type); T is then a copy of the option.  */
  tree mut_opt = NULL_TREE;
  Value () {}
  Value (tree t_, VType *ty) : t (t_), type (ty) {}
  bool ok () const
  {
    return t != NULL_TREE && t != error_mark_node && !is_error (type);
  }
};

Value error_value ();

/* mark_addressable, which needs a function, also for the code that is
   lowered outside one, to type it or to make a constant.  */
void v_mark_addressable (tree x);

/* How the official V compiler reports what a rule of gvc's own refuses,
   which -fv-issue-compatible follows.  */
enum class Upstream { error, warning, note, none };

/* Whether a local of type T may be what an interface value refers to:
   an interface with mutable fields refers to the variable, the field or
   the element that it is made from.  */
bool may_back_iface (VType *t);

/* The type index of T, as typeof(T).idx has it: a stable hash of its
   name.  */
tree type_index_cst (VType *t);

bool stricter_rule (location_t loc, Upstream upstream, const char *gmsgid,
		    ...) ATTRIBUTE_GCC_DIAG (3, 4);

/* Atomic storage (see mark_atomic_decl).  */
bool atomic_ref_p (tree t);
tree atomic_store (tree addr, tree type, tree v);

struct LocalVar
{
  std::string name;
  tree decl = NULL_TREE;	/* Storage (or a pointer to it if is_ref).  */
  VType *type = nullptr;
  bool is_mut = false;
  bool is_ref = false;
  bool is_shared = false;	/* decl is a shared block pointer.  */
  /* A shared variable made with a reference, which shares a copy of
     what it refers to.  */
  bool shared_ref = false;
  bool is_atomic = false;	/* `atomic x := ...`.  */
  /* A mut parameter, receiver or loop variable, which refers to a value
     elsewhere.  */
  bool is_mut_param = false;
  /* A `mut value T` parameter of a generic T.  */
  bool is_generic_mut = false;
  /* A `mut a ?T` parameter, or the capture of one, which points to what
     gcc_mut_opt_type describes.  */
  bool opt_ref = false;
  bool used = false;
  location_t loc = UNKNOWN_LOCATION;
  /* The initializer of an immutable variable, for compile-time string
     evaluation.  */
  Expr *init_expr = nullptr;
  /* A mutable variable whose arrays or maps are those of an immutable
     value that it was initialized with, as `mut b := a`.  */
  bool aliases_immutable = false;
  /* One that was declared as the reference that an immutable variable holds, or
     that a function which got that returns of it: 1, or 2 where the official
     compiler does not see that.  */
  int refs_immutable = 0;
  bool is_param = false;	/* A parameter or a receiver.  */
  bool is_range = false;	/* The variable of a loop over a range.  */
  int unsafe_level = 0;		/* The unsafe blocks that it is in.  */
  /* The reference of `for mut x in &coll`, through which assignments and
     increments change the element, as with the official compiler.  */
  bool auto_deref = false;
  /* An immutable parameter or receiver of a reference type, which == and
     != compare by address.  */
  bool ref_param = false;
  /* The variable of `for x in &array`, 1, or a copy of one, 2, which print
     as the element that they refer to.  */
  int elem_ref = 0;
  bool captured = false;	/* An anonymous function's capture.  */
  /* A capture of a `mut` parameter, which refers to the caller's value
     as the parameter does.  */
  bool captured_ref = false;
  /* Declared by the compiler (err, it, index), not by the program.  */
  bool implicit = false;
};

/* What declares a local variable of the program, for check_shadowing.  */
enum class ShadowKind
{
  decl,		/* x := value  */
  loop,		/* for k, v in ...  */
  guard,	/* if x := expr {  */
  select,	/* select { x := <-ch {  */
  param,	/* A parameter.  */
  receiver,	/* A method's receiver.  */
  lambda	/* A parameter of a lambda or an anonymous function.  */
};

struct SmartCast
{
  std::string path;
  VType *from = nullptr;
  VType *to = nullptr;
  int variant = -1;		/* Sum type variant index.  */
  /* Lets code change what an interface holds, if that may be changed.  */
  bool is_mut = false;
  /* Made with `mut`, `if mut x is T`.  */
  bool says_mut = false;
  /* Made by the else part of an if chain for what a condition tests.  */
  bool in_else_chain = false;
  /* Made for the statements after an `if` whose body leaves, other than
     `if x == none`, or after an assert: as with the official compiler, a
     new variable declared from the narrowed variable alone has its
     declared type.  */
  bool fallthrough = false;
  /* Made by a condition with ||, or by one that a variable holds, for a sum:
     as with the official compiler, its fields and conversions are those of
     the variant, but the value keeps its declared type where it is printed,
     captured, named by typeof or given by an array literal or a branch.  */
  bool weak = false;
  /* The same, as a block inside its own, which is done, assigned to the place
     or to what holds it.  */
  bool weakened = false;
  /* Made by a branch of a match: only an assignment ends it.  */
  bool of_match = false;
};

/* A shared value that a lock block has locked: the pointer to it, and whether
   it is locked only for reading.  */

struct LockedShared
{
  tree ptr = NULL_TREE;
  bool read = false;
};

struct Scope
{
  /* The scope of a block of statements, and of the body of a loop.  The
     casts that the block is made for are in it or in the scopes between it
     and that of the block around it.  */
  bool is_block = false;
  bool is_loop = false;
  std::map<std::string, LocalVar *> vars;
  std::vector<SmartCast> casts;
  /* Locked shared variables, by name.  */
  std::map<std::string, LockedShared> locked;
  /* The variants of a sum that a match branch of several narrows its
     subject to, by the subject's path.  */
  std::map<std::string, std::vector<int> > variant_sets;
  /* The casts of outer scopes that an assignment in this one ended, by
     the index of their scope: back when this scope ends.  */
  std::vector<std::pair<size_t, SmartCast> > ended_casts;
  /* Of those, the ones that a declaration here only hid: they hold again
     after this scope, also after the statement that holds it.  */
  std::vector<std::pair<size_t, SmartCast> > hidden_casts;
  /* The paths whose casts an assignment in a scope inside this one ended:
     ended here too once the statement that holds that scope is done.  */
  std::vector<std::string> end_after;
  /* The paths whose casts such an assignment makes weak then, but in a loop,
     where it ends them, and those that are weak for the rest of this one.  */
  std::vector<std::string> weaken_after, weakened;
};

struct LoopInfo
{
  std::string label;
  tree break_label = NULL_TREE;
  tree continue_label = NULL_TREE;
};

class FnCtx;
/* The innermost lowering context that exists.  */
extern FnCtx *current_fc;

/* Lowering context of one function.  */
class FnCtx
{
public:
  FnCtx () : prev_fc (current_fc) { current_fc = this; }
  ~FnCtx () { current_fc = prev_fc; }
  FnCtx (const FnCtx &) = delete;
  FnCtx &operator= (const FnCtx &) = delete;

  FnInfo *fn = nullptr;
  /* In a function literal, the function that it is in.  */
  FnInfo *enclosing_fn = nullptr;
  /* The body of the function or function literal being lowered.  */
  Block *body = nullptr;
  /* Lowering the place whose field a write changes: the maps of maps on
     its way are looked up rather than given the keys, as with the
     official compiler.  */
  bool field_write = false;
  /* The place that is lowered next is only stored to as a whole, which may be
     a member of a union also in safe code.  */
  bool union_store = false;
  /* Within field_access for a variant of a sum that has the field in common
     with the others, which may not be the one that the sum holds.  */
  bool common_field = false;
  /* The statement whose expression gives the value of the block being
     lowered, which has defers, the value it gives and the type it is
     expected to have.  */
  Stmt *value_stmt = nullptr;
  Value *value_out = nullptr;
  VType *value_expected = nullptr;
  Module *mod = nullptr;
  FileUnit *file = nullptr;
  std::map<std::string, VType *> subst;
  tree fndecl = NULL_TREE;
  VType *ret = nullptr;		/* V return type.  */
  std::vector<Scope> scopes;
  std::vector<tree> stmts;	/* Stack of STATEMENT_LISTs.  */
  std::vector<LoopInfo> loops;
  std::vector<tree> vars;	/* All locals.  */
  int unsafe_depth = 0;
  /* In the body of an @[unsafe] function, or of a function literal in one,
     which is checked outside its unsafe blocks too, as V's documentation has
     it, but only as the official compiler checks it: it may call other
     @[unsafe] functions, and modify what is immutable.  */
  bool unsafe_fn = false;
  /* The variable that the closure being lowered is assigned to, which
     it captures as itself.  */
  std::string self_capture;
  /* The expressions that make closures that are released (see
     ClosureOwner in v-lower.cc), each with the variable that keeps the
     thunk of the closure it makes; and that variable for the closure that
     is made next.  */
  std::map<Expr *, tree> closure_sites;
  tree closure_out = NULL_TREE;
  /* The assignments of a new closure to a variable of a function type,
     which release the closure that it held: the variable that keeps the
     thunk of the one that it holds, and the one that keeps the new one's.  */
  std::map<Stmt *, std::pair<tree, tree> > closure_overwrites;
  /* What of UNSAFE_DEPTH a translated file gives its functions, for
     what still needs an unsafe block of its own there.  */
  int unsafe_auto = 0;
  /* Lowering only for the checks: the result is dropped, and function
     literals, whose bodies were lowered before, are not lowered again.  */
  bool check_only = false;
  /* A nil compared with a reference, or passed to a C function, which may
     be a null reference outside unsafe code.  */
  std::vector<Expr *> null_ok;
  bool discard = false;		/* Throw-away lowering (for typing).  */
  /* Lowering a compile-time condition: the immutable locals whose values
     are known at compile time stand for their initializers (see
     comptime_local_init).  */
  bool ct_fold = false;
  /* Lowering a call that the program does not write, as of str() in a
     string conversion.  */
  bool implicit_call = false;
  /* The constant being resolved, of which the address of an element or of a
     field is taken in its own value, which needs its type and not its
     value.  */
  ConstInfo *own_const = nullptr;
  /* The places that calls in the statement being lowered may replace, and
     whether that means themselves or what is in them: see
     invalidate_casts.  */
  std::vector<std::pair<std::string, bool> > cast_ends;
  /* Making the smart casts of a branch of a match.  */
  bool match_casts = false;
  /* Making the smart casts of the else part of an if chain.  */
  bool else_chain_casts = false;
  /* Making the smart casts of the statements after an `if` or an assert
     (see SmartCast::fallthrough).  */
  bool fallthrough_casts = false;
  /* Lowering a function literal given as an argument, which may leave out
     the last parameters of the function type expected.  */
  bool fn_lit_arg = false;
  /* The options that are none where code is lowered: those of the
     enclosing `if x == none` branches and `if x != none` else branches,
     which a value assigned to them narrows, as with the official
     compiler.  */
  std::vector<std::string> none_places;
  /* Lowering the operand of typeof, which is not evaluated, so it reads
     no shared value.  */
  int type_only = 0;
  /* Within a match expression of numbers for a sum with an f64, whose
     integers promote to f64 (see promoted_arms).  */
  int promote_f64 = 0;
  /* While lowering a match that is the value a function returns.  */
  bool returned_match = false;
  /* The path of a value whose smart cast is not applied, as that of a
     `mut` argument for a parameter of its declared type.  */
  std::string uncast_path;
  /* Lowering the zero value of an array element or a global, made without
     a struct literal, whose null fields are reported as such.  */
  bool implicit_zero = false;
  /* Lowering the value of `$zero(T)` or `$new(T)`, whose required fields are
     not checked.  */
  bool type_zero = false;
  /* Lowering the fields that a literal of an instance of a generic struct
     leaves out, whose null references the official compiler does not
     report.  */
  bool generic_defaults = false;
  /* Closures.  */
  tree static_chain = NULL_TREE;
  /* In an anonymous function, the locals of the functions around it
     that it can see, for -Wshadow.  */
  std::map<std::string, LocalVar *> outer_locals;
  /* In a function with defer(fn) blocks, those and the defers of the body
     itself: how many times each was registered, and its body.  */
  struct FnDefer
  {
    tree count, body;
    bool fn_scope;
  };
  std::vector<FnDefer> fn_defers;
  bool has_fn_defers = false;
  const std::vector<Stmt *> *fn_body_stmts = nullptr;
  /* Lowering a method receiver: an lvalue is wanted, but only to take
     its address for reading.  */
  bool lvalue_for_read = false;
  /* But of a method that changes its receiver.  */
  bool receiver_changes = false;
  /* Lowering a place in a shared value that the official compiler does not
     check to be locked: the array that `<<' appends to, the operand
     of `&'.  */
  bool unlocked_place = false;
  /* Lowering a slice that is written to (a `mut` argument, the receiver
     of sort()...): a slice of a fixed array refers to its elements
     instead of copying them.  */
  bool slice_view = false;
  /* The argument being converted may be kept by the callee: a value
     that it gets a reference to goes on the heap.  */
  bool arg_kept = false;
  /* The instance of a generic function that the last call of one made,
     which `spawn` calls.  */
  FnInfo *last_instance = nullptr;
  /* The argument of a call being lowered, a generic function named as
     which takes its type arguments from the parameter's function type, as
     with the official compiler.  */
  Expr *fn_value_arg = nullptr;
  /* The several values that a branch of an if or a match gives, in
     which `error(...)` is the error of a result of an IError (see
     lower_tuple).  */
  Expr *branch_tuple = nullptr;
  /* Panic recovery: the function has recover() calls in its defers.
     UNWINDING_VAR is set when a panic unwinds through the code that a
     defer protects, RECOVERED_VAR when a deferred recover() stopped it.  */
  bool recover_fn = false;
  tree unwinding_var = NULL_TREE;
  tree recovered_var = NULL_TREE;
  /* The panic that unwound the thread when the function was entered.  */
  tree entry_panic_var = NULL_TREE;
  /* Labels for goto.  */
  std::map<std::string, tree> labels;
  /* Where the function jumps to each, and those that it has.  */
  std::map<std::string, location_t> gotos;
  std::set<std::string> placed_labels;
  /* For `$res()`.  */
  bool in_defer = false;
  /* The map fields of variables that share the maps of an immutable value
     which a clone of a map has replaced, where the code after it in the
     same loop body or defer, if any, and up to the end of the scope of the
     replacement, writes to the clone (see check_alias_write).  */
  struct DetachedField
  {
    LocalVar *var;
    std::string path;
    size_t depth;
    size_t loops;
    bool in_defer;
  };
  std::vector<DetachedField> detached_fields;
  /* The variables of the function whose address is taken, that are given
     as `mut` arguments or receivers, or that closures capture, which may
     replace their fields with anything; computed when first needed.  */
  std::set<std::string> rebind_risky;
  bool rebind_risky_known = false;
  /* The code being lowered runs before the V run time is initialized: a
     @[before_vinit] function, up to BEFORE_INIT_END, the statement of its
     body that calls C._vinit_caller(), if any.  */
  bool before_vinit = false;
  Stmt *before_vinit_end = nullptr;
  /* Where the function is declared, if it is a @[_constructor].  */
  location_t constructor_loc = UNKNOWN_LOCATION;
  /* The value of the return statement being lowered.  */
  Expr *return_value = nullptr;
  /* The expression with a block whose value nothing uses, as it is a
     statement.  */
  Expr *unused_value = nullptr;
  int anon_counter = 0;
  /* Comptime $for bindings: name -> value description.  */
  struct ComptimeBinding
  {
    /* The number of scopes when it was bound: it hides the variables of
       its name in them, as the official compiler has it.  */
    size_t depth = 0;
    std::string kind;		/* "field", "method", "value", "variant",
				   "attr", "param", "string".  */
    VType *owner = nullptr;
    const FieldInfo *field = nullptr;
    FnInfo *method = nullptr;
    const Attr *attr = nullptr;
    int index = 0;
    std::string str;
    VType *type = nullptr;
    /* The attribute schema that `$if attr is Schema` narrows an attribute
       to, whose fields it then has.  */
    VType *schema = nullptr;
  };
  std::map<std::string, ComptimeBinding> ct;
  /* Lowering the arguments of `obj.$method(...)`, whose `...args` of
     strings the parameters take converted to their types.  */
  bool reflected_call = false;
  /* Lowering the branches of an `if` whose condition tests the number of
     parameters of a reflected method, `method.args.len > 1`, where the
     reflected calls that the method cannot take are left out.  */
  int arity_guard = 0;
  /* The structs declared in the function, by name.  */
  std::map<std::string, VType *> local_types;
  /* Lowering the initializers of constants and globals, where a failed
     `!` or `?` panics, as in main.  */
  bool in_init = false;
  /* The expression that gives the value of the initializer.  */
  Expr *init_tail = nullptr;
  /* The variable that a declaration gets as a reference to what it refers
     to (see captured_heap_ref).  */
  Expr *ref_tail = nullptr;
  /* What follows the call being lowered: giving the options that were
     its `mut` arguments their new values.  */
  std::vector<tree> after_call;
  /* Lowering the arguments of a call that `spawn` makes.  */
  bool spawn_args = false;

  TypeCtx tctx () const
  {
    TypeCtx c;
    c.mod = mod;
    c.file = file;
    c.subst = subst.empty () ? nullptr : &subst;
    c.locals = local_types.empty () ? nullptr : &local_types;
    c.fc = const_cast<FnCtx *> (this);
    return c;
  }

  /* Statements.  */
  void add (tree stmt);
  void push_stmts ();
  tree pop_stmts ();
  void push_scope ();
  void pop_scope ();

  /* Locals.  */
  tree make_var (tree type, const char *name = nullptr);
  tree tmp (tree type) { return make_var (type, nullptr); }
  tree tmp_for (VType *t) { return make_var (gcc_type (t), nullptr); }
  LocalVar *declare (const std::string &name, VType *type, tree decl,
		     bool is_mut, location_t loc);
  LocalVar *lookup_var (const std::string &name);
  const SmartCast *find_cast (const std::string &path);
  const std::vector<int> *find_variant_set (const std::string &path);

  VType *resolve (TypeRef *t) { return resolve_type (t, tctx ()); }
  VType *subst_type (VType *t) { return substitute (t, subst); }

private:
  FnCtx *prev_fc;
};

/* v-call.cc */
void unify (VType *param, VType *arg, std::map<std::string, VType *> &out);

/* v-ctrl.cc */
void lambda_captures (FnCtx &fc, Expr *e,
		      const std::vector<std::string> &params,
		      std::vector<Capture> &out);
bool bind_fn_lit_generics (FnCtx &fc, FnDecl *fd, VType *expected,
			   location_t loc,
			   std::map<std::string, VType *> &out);

/* v-lower.cc */
void check_shadowing (FnCtx &fc, const std::string &name, location_t loc,
		      ShadowKind kind, VType *type = nullptr);
std::map<std::string, LocalVar *> visible_locals (FnCtx &fc);
tree lower_block (FnCtx &fc, Block *b, bool loop = false);
void lower_stmt (FnCtx &fc, Stmt *s);
void lower_stmts (FnCtx &fc, const std::vector<Stmt *> &stmts, size_t from);
bool defers_have_recover (Block *b);
bool is_slice_expr (Expr *e);
VType *type_meta (VType *t, const std::string &name);
VType *typeof_meta_type (FnCtx &fc, Expr *e);
Value reflected_attribute (FnCtx &fc, const Attr *a, location_t loc);
Value reflected_value (FnCtx &fc, const std::string &var, location_t loc);
Value lower_slice_view (FnCtx &fc, Expr *e);
void begin_recover (FnCtx &fc, Block *body);
/* Whether the block B registers defer(fn) blocks, and the code BODY of a
   function that does with those that run when it returns.  */
bool registers_fn_defers (Block *b);
/* The attributes AS as reflection at run time has them.  */
Attrs legacy_attrs (FnCtx &fc, const Attrs &as, bool schemas = false);
/* The functions that fill the tables of the module v.reflection.  */
std::vector<tree> reflection_table_functions ();
tree finish_fn_defers (FnCtx &fc, tree body);
tree finish_recover (FnCtx &fc, tree body, VType *ret);
Value lower_block_value (FnCtx &fc, Block *b, VType *expected,
			 bool push_scope = true, bool unused = false);
void check_or_value (FnCtx &fc, Expr *e, const Value &bv, VType *t,
		     bool unused, int errors);
void check_labels (FnCtx &fc);
bool alike_under_aliases (VType *a, VType *b);
void check_ref_of_const (FnCtx &fc, Expr *rhs);
void report_silent_failure ();
tree build_return (FnCtx &fc, tree val);
tree build_panic (const std::string &msg, location_t loc);
tree build_panic_str (tree str, location_t loc);
void emit_fn_body (FnInfo *f);
void queue_job (std::function<void ()> job);
tree new_function (const std::string &symbol, tree fntype, bool comdat,
		   bool is_public = true);
void finish_function (tree fndecl, tree body, std::vector<tree> &vars);
tree build_stmt_list (std::vector<tree> &v);
tree local_label (FnCtx &fc);

/* v-expr.cc */
Value lower_expr (FnCtx &fc, Expr *e, VType *expected = nullptr);
bool ctfe_lower (FnCtx &fc, Expr *e, Value *out);
Value ctfe_lower_call (FnCtx &fc, Expr *e, VType *expected);
void lower_module_init (Module *m);
void lower_asm (FnCtx &fc, Stmt *s);
tree ctfe_forbid (FnCtx &fc, location_t loc, const std::string &what);
Value lower_lvalue (FnCtx &fc, Expr *e);
Value convert_to (FnCtx &fc, Value v, VType *to, location_t loc,
		  const char *ctx = nullptr);
bool assignable (VType *from, VType *to, Value *v = nullptr);
Value default_literal (Value v);
Value rvalue (FnCtx &fc, Value v);
tree stabilize (FnCtx &fc, tree t);
tree save_to_tmp (FnCtx &fc, tree t);
tree read_now (FnCtx &fc, tree t);
bool later_changes (const std::vector<Expr *> &list, size_t i);
tree addr_of (FnCtx &fc, Value v);
Value deref (Value v);
Value deref_place (Value v);
Value build_binop (FnCtx &fc, TokKind op, Value a, Value b, location_t loc);
bool slice_index_arg (FnCtx &fc, FnInfo *ov, Expr *e, Value &out);
Value atomic_update (FnCtx &fc, tree addr, VType *vt, TokKind op, Value rhs,
		     location_t loc);
Value build_eq (FnCtx &fc, Value a, Value b, location_t loc, bool ne);
Value to_string (FnCtx &fc, Value v, location_t loc, bool quote = false,
		 int indent = 0);
Value wrap_option (FnCtx &fc, Value v, VType *opt, location_t loc);
Value option_none (VType *opt);
Value result_error (FnCtx &fc, Value err, VType *res, location_t loc);
Value to_iface (FnCtx &fc, Value v, VType *iface, location_t loc);

/* The interface value V, of any interface, as one of IFACE, whose method
   table is looked up at run time from the type that V holds.  */
tree recast_iface (FnCtx &fc, tree v, VType *iface, VType *from = nullptr);
/* Whether what the lvalue O, an interface of type FROM, holds implements the
   interface IFACE.  */
tree iface_holds_iface (tree o, VType *from, VType *iface);

/* Whether the elements of the array or fixed array type A become values
   of the interface IFACE: values, references to values or other
   interfaces' values that implement it.  */
bool elems_to_iface (VType *a, VType *iface);

/* A new array of type TO, of interfaces, of the elements of the array or
   fixed array V converted to them.  */
Value array_to_ifaces (FnCtx &fc, Value v, VType *to, location_t loc);
void for_each (FnCtx &fc, Value arr, location_t loc,
	       std::function<void (Value, tree, tree)> body);
bool returns_failure (FnCtx &fc, Expr *e, VType *rt);

/* The sum that the place E holds, read without its smart casts, if they
   narrow it to an interface, and T is a variant of the sum, whose index
   is then *IDX: as with the official compiler, a test of such a type
   tests the sum's tag.  Otherwise a value that is not ok.  */
Value narrowed_sum (FnCtx &fc, Expr *e, VType *t, int *idx);

/* The kind of what T refers to, through all its references.  */
TypeKind pointee_kind (VType *t);

/* The variants by which the sum SUM holds T, through variants that are
   sums themselves, as the official compiler looks through them: the
   sums and the indexes of their variants, outermost first.  */
typedef std::vector<std::pair<VType *, int> > VariantPath;
bool nested_variant_path (VType *sum, VType *t, VariantPath &out);

/* Whether the sum S holds what PATH leads to.  */
tree nested_variant_test (tree s, const VariantPath &path);

Value to_sum (FnCtx &fc, Value v, VType *sum, location_t loc);
Value make_sum (VType *sum, int idx, tree payload);
int sum_variant_index (VType *sum, VType *t);
const std::vector<VType *> &sum_variants (VType *t);
bool number_widens (VType *f, VType *t);
bool union_read_ok (FnCtx &fc, Value &m, location_t loc,
		    Upstream upstream = Upstream::none);
Value field_access (FnCtx &fc, Value obj, const std::string &name,
		    location_t loc, bool quiet = false,
		    const std::vector<int> *only = nullptr);
Value index_array (FnCtx &fc, Value arr, Value idx, location_t loc,
		   bool check = true, bool store = false);
tree gated_index (FnCtx &fc, tree i, tree len);
tree index_int (FnCtx &fc, tree i);
Value index_value (FnCtx &fc, Value v, location_t loc);
bool mut_ref_number_param (FnCtx &fc, Expr *e);
LocalVar *v_printed_var (FnCtx &fc, const Value &v);
bool v_weak_cast (FnCtx &fc, Expr *e, std::string *path);

/* While it exists, the expression E has its declared type where a weak cast
   narrows it.  */
/* While one is alive, what is lowered is not part of the place that is being
   lowered to be read, as the arguments of a call in it are not.  */

struct OtherPlaces
{
  FnCtx &fc;
  bool for_read, changes;
  OtherPlaces (FnCtx &f)
    : fc (f), for_read (f.lvalue_for_read), changes (f.receiver_changes)
  {
    fc.lvalue_for_read = fc.receiver_changes = false;
  }
  ~OtherPlaces ()
  {
    fc.lvalue_for_read = for_read;
    fc.receiver_changes = changes;
  }
  OtherPlaces (const OtherPlaces &) = delete;
  OtherPlaces &operator= (const OtherPlaces &) = delete;
};

struct WholeValue
{
  FnCtx &fc;
  std::string saved;
  bool weak;
  WholeValue (FnCtx &f, Expr *e) : fc (f), saved (f.uncast_path)
  {
    std::string p;
    weak = v_weak_cast (fc, e, &p);
    if (weak)
      fc.uncast_path = p;
  }
  ~WholeValue () { fc.uncast_path = saved; }
  WholeValue (const WholeValue &) = delete;
  WholeValue &operator= (const WholeValue &) = delete;
};
bool holds_whole (VType *a, VType *et);
tree array_data_ptr (tree arr, VType *elem);
std::string qualified_type_name (VType *t);
tree arr_field (tree arr, const char *name);
tree str_field (tree s, const char *name);
tree opt_state (tree opt);
tree opt_data (tree opt);
tree res_err (tree res);
Value lower_if (FnCtx &fc, Expr *e, VType *expected, bool as_stmt);
Value lower_match (FnCtx &fc, Expr *e, VType *expected, bool as_stmt);
Value lower_or (FnCtx &fc, Expr *e, VType *expected);
Value lower_string_interp (FnCtx &fc, Expr *e);
Value lower_struct_init (FnCtx &fc, Expr *e, VType *expected);
bool type_has_defaults (VType *t, int depth = 0);
bool may_change_state (Expr *e);
bool late_target_p (FnCtx &fc, Expr *l);
bool late_place_p (FnCtx &fc, Expr *l, Expr *value);
Expr *pre_evaluate_indexes (FnCtx &fc, Expr *l);
Value value_to_tmp (FnCtx &fc, Value v);
Value default_value (FnCtx &fc, VType *t, location_t loc);
bool v_converts_quietly (FnCtx &fc, VType *from, VType *to, const char *ctx);
bool generic_call_p (FnCtx &fc, Expr *e);
tree global_var_decl (const std::string &symbol, tree type, bool external);
Value lower_array_lit (FnCtx &fc, Expr *e, VType *expected);
Value lower_map_lit (FnCtx &fc, Expr *e, VType *expected);
Value make_array_from (FnCtx &fc, VType *arr_type,
		       const std::vector<tree> &elems);
Value lower_cast (FnCtx &fc, VType *to, Expr *arg, location_t loc);
bool call_borrowed_addr_p (Expr *e);
bool fixed_array_ref_ok (FnCtx &fc, Expr *x);
bool v_fn_may_keep_param (FnInfo *f, int idx);
tree v_sum_payload (tree s, VType *sum, int idx);
tree v_sum_tag (tree s);
LocalVar *v_declare_local (FnCtx &fc, const std::string &name, VType *t,
			   tree init, bool is_mut, location_t loc);
Value lower_ident (FnCtx &fc, Expr *e, VType *expected);
Value lower_selector (FnCtx &fc, Expr *e, VType *expected);
Value lower_assign_value (FnCtx &fc, Expr *lhs, Value rhs, location_t loc);
std::string read_locked_part (FnCtx &fc, Expr *x);
bool writable_ok (FnCtx &fc, const Value &lv, Expr *lhs, location_t loc,
		  TokKind op);
bool expr_path (Expr *e, std::string &out);
/* Narrow the place SUBJECT_EXPR of type FROM to TO, the variant VARIANT
   of a sum, or -1, in the current scope.  */
void push_cast (FnCtx &fc, Expr *subject_expr, VType *from, VType *to,
		int variant);
VType *expr_static_type (FnCtx &fc, Expr *e);
bool first_last_call (Expr *e);

/* The function that a call of NAME alone calls, or null.  */
FnInfo *find_fn_named (FnCtx &fc, const std::string &name);
bool exclusive_closure_fn_p (FnInfo *f);
bool fresh_closure_value_p (FnCtx &fc, Expr *e);
tree called_closure_var (FnCtx &fc, Expr *call, std::vector<Expr *> &sites);
/* How the parameters of the functions compared differ: a reference that is
   not `mut` stands for one that is, or the other way round.  */
enum { FN_REF_READS = 1, FN_REF_CHANGES = 2 };
bool fn_types_compatible (VType *a, VType *b, bool *needs_unsafe,
			  int *refs = nullptr);
Value auto_deref_target (FnCtx &fc, Expr *lhs, Value lv, VType *rhs);
VType *expr_type_quiet (FnCtx &fc, Expr *e);
int type_indirections (VType *t);
Expr *strip_parens (Expr *e);
/* The constant that is being resolved whose element or field X is, if its type
   shows from the literal that it is; it is then declared.  */
ConstInfo *own_constant (FnCtx &fc, Expr *x);
void infix_operands (FnCtx &fc, Expr *e, VType *expected, Value &a,
		     Value &b);
Value compare_narrowed_sum (FnCtx &fc, Expr *e, Value a, Value b);
bool iface_declares_str (VType *t);
/* A new shared block of the type SH, holding VAL.  */
tree new_shared_block (FnCtx &fc, VType *sh, tree val);
Value lower_shared_element (FnCtx &fc, Expr *e);
bool shared_block (FnCtx &fc, Expr *x, tree *blk, std::string *name,
		   VType **type = nullptr);
tree locked_shared (FnCtx &fc, const std::string &name);
bool unlocked_shared_map (FnCtx &fc, Expr *x, tree *blk, std::string *name,
			  bool *is_array = nullptr);
bool refuse_unlocked_read (FnCtx &fc, Expr *x, const char *what);
Expr *self_locking_read (Expr *e, bool *array = nullptr,
			 bool *changes = nullptr);
bool shared_path (FnCtx &fc, Expr *x, std::string &out);
bool promoted_field_p (FnCtx &fc, Expr *x);
GlobalInfo *find_global (Module *m, const std::string &name);
Value with_shared_locked (FnCtx &fc, tree blk, const std::string &name,
			  bool read, const std::function<Value ()> &lower);
Value smartcast_value (FnCtx &fc, Value v, const SmartCast &c);
VType *common_type (VType *a, VType *b);
tree range_ended (FnCtx &fc, Value i, Value end);
Value searched_value (FnCtx &fc, Value x, VType *et, location_t loc);
Value map_key_value (FnCtx &fc, Value k, VType *kt, location_t loc);
Value stored_value (FnCtx &fc, Value v, VType *et, location_t loc,
		    const char *ctx = nullptr);
bool refuse_int_as_float (FnCtx &fc, const Value &v, VType *to,
			  location_t loc, const char *ctx);
Value build_compare (FnCtx &fc, TokKind op, Value a, Value b,
		     location_t loc);
tree build_bool (bool b);
bool type_contains_pointers (VType *t);
/* The builtin type with the name N, such as int or voidptr, or null.  */
VType *primitive_type (const std::string &n);
tree elem_size_tree (VType *t);
Value zero_val (VType *t);
Value lower_enum_shorthand (FnCtx &fc, const std::string &name, VType *t,
			    location_t loc);
bool is_type_expr (FnCtx &fc, Expr *e, VType **out);
Value lower_lambda_as_fn (FnCtx &fc, Expr *e, VType *fn_t);
Value lower_fn_lit (FnCtx &fc, Expr *e, VType *expected);
Value heap_box (FnCtx &fc, Value v);
bool unaligned_place_p (tree t);
Value lend_place (FnCtx &fc, Value v, bool kept, bool write_back,
		  location_t loc);

/* v-call.cc */
Value lower_call (FnCtx &fc, Expr *e, VType *expected);
Value call_fn (FnCtx &fc, FnInfo *f, Value *recv, std::vector<Expr *> &args,
	       location_t loc, VType *expected, Expr *call = nullptr);
Value call_method_value (FnCtx &fc, FnInfo *f, Value recv,
			 std::vector<Value> args, location_t loc);
Value lower_spawn (FnCtx &fc, Expr *e);
void discard_threads (Expr *e);
Value builtin_method (FnCtx &fc, Value recv, Expr *call,
		      const std::string &name, std::vector<Expr *> &args,
		      VType *expected, bool *handled);
Value array_push (FnCtx &fc, Value arr, Value elem, location_t loc,
		  bool many);
Value call_iface_method (FnCtx &fc, Value obj, const std::string &name,
			 std::vector<Value> args, location_t loc);
Value map_get (FnCtx &fc, Value m, Value key, location_t loc, bool *found);
tree map_key_ptr (FnCtx &fc, Value key, VType *ktype);
Value map_lvalue (FnCtx &fc, Value m, Value key, location_t loc);
Value map_read_place (FnCtx &fc, Value m, Value key, location_t loc);
Value array_contains (FnCtx &fc, Value arr, Value elem, location_t loc);
Value lower_print (FnCtx &fc, Expr *e, int fd, bool nl);
Value clone_array_deep (Value d, VType *et, VType *type);
Value implicit_slice_clone (FnCtx &fc, Expr *r, Value v, bool dest_mut);
/* X of `&[]T(x)`, E, which refers to the array X as such.  */
Expr *array_header_cast_arg (Expr *e);
extern std::set<Expr *> bound_mut_ref_sites;

/* Whether the block B ends by leaving it: return, break, continue, goto,
   panic or exit.  */
bool block_exits (Block *b);
bool only_asm_p (FnCtx &fc, Block *b, bool *some = nullptr);
void check_noreturn_body (FnCtx &fc, FnDecl *d);
extern bool iface_mut_arg;
extern Expr *iface_read_src;
void check_missing_return (FnCtx &fc, FnDecl *d, VType *ret, bool literal);

/* See begin_closure_heap_locals.  */
struct HeapLocalsState;
HeapLocalsState *begin_closure_heap_locals (FnDecl *fd, Module *mod,
					    const std::vector<VType *> &ptypes);
void end_closure_heap_locals (HeapLocalsState *s);

/* Bind `err` to the error ERR in the current scope, on the heap if its
   address is taken.  */
void v_declare_err (FnCtx &fc, tree err, location_t loc);

/* v-gen.cc */
tree typeinfo_decl (VType *t);
unsigned HOST_WIDE_INT wanted_align (tree type);
void align_decl (tree decl);
tree typeinfo_base (tree ti);
VType *deep_unalias (VType *t);
/* A read-only variable NAME of TYPE, one in the whole program.  */
tree comdat_var (const std::string &name, tree type);
tree iface_holds_type (tree ti, VType *ct);
/* The value of E to print or interpolate: as with the official compiler,
   one narrowed from an alias of a sum that declares str(), itself or
   through an alias, or of a shared variable, prints whole.  */
Value lower_print_operand (FnCtx &fc, Expr *e);
VType *issue_arith_type (Expr *x, VType *t);
bool iface_narrowed_p (FnCtx &fc, Expr *x);
tree itab_decl (VType *concrete, VType *iface, bool of_ref = false);
tree itab_of_ref (tree itab);
tree str_fn_decl (VType *t, bool boxed = false);
bool emit_boxed_iface_str ();
tree str_guard_key (tree p, VType *t);
tree eq_fn_decl (VType *t);
tree enum_name_fn (VType *t);
bool has_custom_str (VType *t, FnInfo **f);
tree closure_tramp (FnCtx &fc, tree fnaddr, tree env, VType *fn_t);
std::string compile_template (const std::string &path, std::string &err);
Value bound_method_closure (FnCtx &fc, Value obj, const std::string &name,
			    const std::vector<VType *> &ps,
			    const std::vector<bool> &pm, VType *ret,
			    bool variadic, bool by_ref, bool mut_recv,
			    location_t loc);
tree iface_method_slot (VType *iface, const std::string &name, int *index);
int iface_field_index (VType *iface, const std::string &name);
tree itab_type (VType *iface);

/* v-builtins.cc */
tree rt (const char *name);
void init_runtime_decls ();

/* v-comptime.cc */
Value lower_comptime_call (FnCtx &fc, Expr *e, VType *expected);
Value lower_at_ident (FnCtx &fc, Expr *e);
bool eval_comptime_cond (FnCtx &fc, Expr *cond);
Expr *comptime_local_init (FnCtx &fc, Expr *e);
Expr *comptime_type_match (FnCtx &fc, Expr *e);
void lower_comptime_for (FnCtx &fc, Stmt *s);
void lower_comptime_if (FnCtx &fc, Stmt *s);
Value lower_comptime_selector (FnCtx &fc, Expr *e, VType *expected);
bool comptime_string (FnCtx &fc, Expr *e, std::string &out);
/* The narrowings of attributes to their schemas that the compile-time
   condition E, which holds, gives, in the bindings that they change, as
   they were.  */
std::string bind_ref_pattern (FnCtx &fc, Expr *e);
void narrow_attr_schemas (FnCtx &fc, Expr *e,
			  std::vector<std::pair<std::string, VType *> > &saved,
			  bool truth = true);

/* Utilities.  */
tree v_int_type ();
tree build_string_literal_v (const std::string &s);
std::string fn_display_name (FnCtx &fc);
std::string loc_file (location_t loc);
int loc_line (location_t loc);
long long parse_int_text (const std::string &s, bool *ok);
time_t build_time ();
void report_field_deprecation (FnCtx &fc, VType *t, const std::string &name,
			       location_t loc);

/* @[before_vinit] (v-lower.cc).  */
bool fn_is_before_vinit (FnInfo *f);
void before_vinit_check_call (FnCtx &fc, FnInfo *f, location_t loc);
void before_vinit_check_indirect (FnCtx &fc, location_t loc, const char *what);
void before_vinit_check_const (FnCtx &fc, ConstInfo *c, location_t loc);
void before_vinit_check_global (FnCtx &fc, GlobalInfo *g, location_t loc);
void before_vinit_check_rt (const char *name);

/* Null zero values (v-ctrl.cc).  */
std::string project_root_of (const std::string &dir);
const char *null_zero_kind (VType *t);
bool refuse_bare_iface (VType *t, location_t loc);
bool refuse_shared_reference (VType *t, location_t loc);
bool zero_struct_null_field (VType *u, std::string *field, const char **kind,
			     bool locks = false);
const char *null_in_zero (VType *t, std::string *field, bool raw,
			  int depth = 0);

/* Names of C functions (v-cnames.cc).  */
bool c_memory_function_p (const std::string &name);
void check_section_name (const std::string &name, bool function,
			 location_t loc);

/* Functions that @[unsafe] marks (v-call.cc).  */
bool unsafe_rule (const FnCtx &fc, location_t loc, Upstream upstream,
		  const char *gmsgid, ...) ATTRIBUTE_GCC_DIAG (4, 5);
Upstream unless_generic (const FnCtx &fc, Upstream upstream);
bool unsafe_calls_ok (FnCtx &fc);
void check_unsafe_call (FnCtx &fc, FnInfo *f, location_t loc,
			Upstream priv = Upstream::error);
bool may_use_private (FnCtx &fc, Module *of);
bool check_visible_fn (FnCtx &fc, FnInfo *f, location_t loc,
		       Upstream priv = Upstream::error);
bool check_visible_field (FnCtx &fc, VType *t, const std::string &name,
			  location_t loc);
bool unsafe_fn_value_ok (FnCtx &fc, FnInfo *f, location_t loc,
			 Upstream priv = Upstream::error);

/* Whether FC lowers code that keeps the rules of C (v-expr.cc).  */
bool c_interop_code (FnCtx &fc);

/* The value of the local variable LV (v-expr.cc).  */
Value local_value (FnCtx &fc, LocalVar *lv);

/* Options passed to `mut a ?T` parameters.  */
bool mut_opt_param_p (VType *t);
tree mut_opt_value (tree d, VType *opt);
tree mut_opt_payload (FnCtx &fc, tree d, VType *opt);
Value mut_opt_read (FnCtx &fc, tree d, VType *opt);
void mut_opt_store (FnCtx &fc, tree d, VType *opt, tree v);
tree mut_opt_address (FnCtx &fc, VType *opt, tree value, tree home,
		      bool kept);

/* The C rules of the scalars of translated files (v-ctrans.cc).  */
bool translated_code (FnCtx &fc);
bool c_scalar (VType *t);
bool c_floating (VType *t);
int c_bits (VType *t);
VType *c_promote (VType *t);
VType *c_common (VType *a, VType *b);
VType *c_unsigned_of (VType *t);
Value c_narrow_int (Value v);
Value c_truth (FnCtx &fc, Value v);
Value c_convert (FnCtx &fc, Value v, VType *to);
Value c_wide_literal (const std::string &text, Value v);

/* Aliases of immutable data (v-lower.cc).  */
void check_alias_write (FnCtx &fc, Expr *lhs, bool increment);
void check_ref_param_given (FnCtx &fc, Expr *x);
void invalidate_casts (FnCtx &fc, Expr *x, bool self);
bool narrowed_from_other (FnCtx &fc, Expr *x, VType *t);
void end_casts_here (FnCtx &fc, Expr *x, bool self);
void end_casts_path (FnCtx &fc, const std::string &path, bool self);
void check_alias_elements (FnCtx &fc, Expr *recv);


} // namespace vfe

#endif /* GCC_V_LOWER_H */
