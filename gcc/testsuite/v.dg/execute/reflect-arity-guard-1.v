// Branches of an `if` that tests the number of parameters of a reflected
// method leave out the calls that the method cannot take, as V's
// documentation has it, and method.params is method.args.  The official
// compiler gives the option parameter of `optional` a NUL byte for the
// string 'many' of the spread.
struct Ctx {
mut:
	called []string
}

struct App {}

fn (app &App) one(mut ctx Ctx) {
	ctx.called << 'one'
}

fn (app &App) many(mut ctx Ctx, value string) {
	ctx.called << value
}

fn (app &App) optional(mut ctx Ctx, value ?string) {
	ctx.called << (value or { 'optional' })
}

fn dispatch(app &App, mut ctx Ctx, enabled bool, args []string) {
	$for method in App.methods {
		if method.args.len > 1 && enabled {
			app.$method(mut ctx, ...args)
		} else {
			app.$method(mut ctx)
		}
	}
}

fn dispatch_params(app &App, mut ctx Ctx, enabled bool) {
	$for method in App.methods {
		if enabled && method.params.len == 1 {
			app.$method(mut ctx)
		} else if method.params.len > 1 {
			app.$method(mut ctx, 'given')
		}
	}
}

fn main() {
	app := &App{}
	mut ctx := Ctx{}
	dispatch(app, mut ctx, true, ['many'])
	println(ctx.called)
	ctx.called.clear()
	dispatch(app, mut ctx, false, ['many'])
	println(ctx.called)
	ctx.called.clear()
	dispatch_params(app, mut ctx, true)
	println(ctx.called)
	$for method in App.methods {
		println('${method.name} ${method.params.len} ${method.args.len}')
	}
}

// { dg-output-file "reflect-arity-guard-1.out" }
