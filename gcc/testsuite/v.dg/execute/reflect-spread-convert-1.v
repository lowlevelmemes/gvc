// The strings of `...args` in a reflected method call are converted to
// the numbers and bools that the method's parameters are, as the
// official compiler converts them.
struct App {}

fn (a App) m(i int, f f64, b bool, u u8, s string, x i64) string {
	return '${i} ${f} ${b} ${u} ${s} ${x}'
}

struct Ctx {
mut:
	response string
}

struct Routes {}

fn (r &Routes) one(mut ctx Ctx, number int) {
	ctx.response = '${number + 1}'
}

fn (r &Routes) many(mut ctx Ctx, name string, number int) {
	ctx.response = '${name}: ${number * 2}'
}

fn dispatch(r &Routes, mut ctx Ctx, name string, args []string) {
	$for method in Routes.methods {
		if method.name == name {
			r.$method(mut ctx, ...args)
			return
		}
	}
}

fn main() {
	args := ['42', '2.5', 'true', '300', 'str', '-7']
	$for method in App.methods {
		println(App{}.$method(...args))
	}
	other := ['abc', 'x', 'yes', '-1', '', '9999999999']
	$for method in App.methods {
		println(App{}.$method(...other))
	}
	mut ctx := Ctx{}
	dispatch(&Routes{}, mut ctx, 'one', ['41'])
	println(ctx.response)
	dispatch(&Routes{}, mut ctx, 'many', ['V', '21'])
	println(ctx.response)
}

// { dg-output-file "reflect-spread-convert-1.out" }
