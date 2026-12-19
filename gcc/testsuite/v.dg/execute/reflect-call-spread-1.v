// `...args` after the arguments that a reflected method takes supplies
// none, and is not looked at, as V's documentation has it.
struct Ctx {
mut:
	log []string
}

struct App {}

fn (app &App) one(mut ctx Ctx) {
	ctx.log << 'one'
}

fn (app &App) two(mut ctx Ctx, a string) {
	ctx.log << 'two ${a}'
}

fn call_all(app &App, mut ctx Ctx, args []string) {
	$for method in App.methods {
		app.$method(mut ctx, ...args)
	}
}

fn main() {
	app := &App{}
	mut ctx := Ctx{}
	call_all(app, mut ctx, ['x'])
	call_all(app, mut ctx, ['y', 'z'])
	println(ctx.log)
}

// { dg-output-file "reflect-call-spread-1.out" }
