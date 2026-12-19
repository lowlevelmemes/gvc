/* panic.c -- Panics that unwind the stack, for recover().
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of the GNU V run-time library (libv).

Libv is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

Libv is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

Under Section 7 of GPL version 3, you are granted additional
permissions described in the GCC Runtime Library Exception, version
3.1, as published by the Free Software Foundation.

You should have received a copy of the GNU General Public License and
a copy of the GCC Runtime Library Exception along with this program;
see the files COPYING3 and COPYING.RUNTIME respectively.  If not, see
<http://www.gnu.org/licenses/>.  */

/* V's defers are exception cleanups (TRY_FINALLY_EXPR in the front end),
   so a forced unwind of the stack runs them, newest first, like the
   unwinding of a thread cancellation.  A function whose defers call
   recover() has, around its body, a cleanup that returns normally when
   one of them stopped the panic, abandoning the unwind.

   This file is only linked into programs that call recover(): the front
   end references __v_recover there.  Other programs print the message
   of a panic and exit without running defers, as V specifies.  */

#include "config.h"
#include "v.h"
#include <unwind.h>

typedef struct v_panic
{
  struct _Unwind_Exception ue;
  v_string msg;
  int recovered;
  struct v_panic *prev;
} v_panic;

/* The panics that unwind the current thread, innermost first.  */
static __thread v_panic *cur_panic;

static void
panic_cleanup (_Unwind_Reason_Code reason, struct _Unwind_Exception *ue)
{
  (void) reason;
  (void) ue;
}

static _Unwind_Reason_Code
panic_stop (int version, _Unwind_Action actions,
	    _Unwind_Exception_Class cls, struct _Unwind_Exception *ue,
	    struct _Unwind_Context *ctx, void *param)
{
  (void) version;
  (void) cls;
  (void) ctx;
  (void) param;
  if (actions & _UA_END_OF_STACK)
    {
      /* Nothing recovered the panic, and every defer ran.  As with the
	 official compiler, a panic in a defer that ran for an earlier
	 one, which it aborted, shows after it: `first`, then a line
	 `\tpanic: second`, and `first [recovered]` where the defer had
	 recovered the earlier one.  */
      v_panic *p = (v_panic *) ue;
      v_string msg = p->msg;
      for (v_panic *q = p->prev; q; q = q->prev)
	{
	  v_string sep = q->recovered ? V_LIT (" [recovered]\n\tpanic: ")
				      : V_LIT ("\n\tpanic: ");
	  msg = __v_string_concat (__v_string_concat (q->msg, sep), msg);
	}
      __v_panic_print (msg);
      __v_glue_exit (1);
    }
  return _URC_NO_REASON;
}

/* Unwind the stack for a panic with MSG.  Returns only when the stack
   cannot be unwound.  */

void
__v_panic_unwind (v_string msg)
{
  v_panic *p = (v_panic *) __v_alloc (sizeof (v_panic));
  /* "GNUCV\0PA".  */
  p->ue.exception_class = 0x474e554356005041ULL;
  p->ue.exception_cleanup = panic_cleanup;
  p->msg = msg;
  p->prev = cur_panic;
  cur_panic = p;
  _Unwind_ForcedUnwind (&p->ue, panic_stop, p);
  cur_panic = p->prev;
}

/* recover(), called directly in a defer: UNWINDING says whether a panic
   runs the defer.  Stops the innermost panic and returns its message.  */

bool
__v_recover (bool unwinding, v_string *msg)
{
  v_panic *p = cur_panic;
  if (!unwinding || !p || p->recovered)
    return false;
  p->recovered = 1;
  *msg = p->msg;
  return true;
}

/* The panic that unwinds the thread, or null: a function that recovers
   panics notes it when it is entered.  */

void *
__v_panic_current (void)
{
  return cur_panic;
}

/* Whether a defer recovered the panic that unwinds the thread.  */

bool
__v_panic_recovered (void)
{
  return cur_panic && cur_panic->recovered;
}

/* A function that recovered a panic returns normally.  Those raised since it
   was entered, when ENTRY unwound the thread, are over: the recovered one,
   and those that it replaced.  ENTRY, if any, runs the defer that called
   the function, and goes on after it.  */

void
__v_panic_end (void *entry)
{
  cur_panic = (v_panic *) entry;
}

/* Continue the unwinding of the current panic, at the end of an
   exception cleanup of the front end.  */

void
__v_panic_resume (void)
{
  v_panic *p = cur_panic;
  if (!p)
    __v_panic_cstr ("internal error: no panic to resume");
  _Unwind_Resume (&p->ue);
  __builtin_unreachable ();
}
