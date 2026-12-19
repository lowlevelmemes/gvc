// A map field of a copy of an immutable value replaced with a clone may be
// written into only where nothing could have replaced it again, as with
// the official compiler, which also refuses all of these but the last:
// there, the deferred write runs after the copy shares the map again.
struct Ctx {
mut:
	m map[int]int
	a []int
}

fn (mut c Ctx) reset() {
	c.m = map[int]int{}
}

fn id(m map[int]int) map[int]int {
	return m
}

fn g(mut c Ctx) {}

fn after_branch(ctx Ctx, b bool) {
	mut c := ctx
	if b {
		c.m = ctx.m.clone()
	}
	c.m[2] = 2 // { dg-error "aliases mutable data" }
}

fn not_a_clone(ctx Ctx) {
	mut c := ctx
	c.m = id(ctx.m)
	c.m[3] = 3 // { dg-error "aliases mutable data" }
	c.m = {
		1: 2
	}
	c.m[4] = 4 // { dg-error "aliases mutable data" }
}

fn shared_again(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	c = ctx
	c.m[5] = 5 // { dg-error "aliases mutable data" }
	c.m = ctx.m.clone()
	c.m = ctx.m
	c.m[6] = 6 // { dg-error "aliases mutable data" }
}

fn array_field(ctx Ctx) {
	mut c := ctx
	c.a = ctx.a.clone()
	c.a[0] = 6 // { dg-error "aliases mutable data" }
}

fn referred(ctx Ctx) {
	mut c := ctx
	r := &c
	c.m = ctx.m.clone()
	c.m[8] = 8 // { dg-error "aliases mutable data" }
	_ = r
}

fn mut_argument(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	g(mut c)
	c.m[9] = 9 // { dg-error "aliases mutable data" }
}

fn mut_method(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	c.reset()
	c.m[14] = 14 // { dg-error "aliases mutable data" }
}

fn in_loop(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	for i in 0 .. 2 {
		c.m[i] = 12 // { dg-error "aliases mutable data" }
	}
}

fn captured(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	h := fn [mut c] () {}
	c.m[16] = 16 // { dg-error "aliases mutable data" }
	h()
}

fn deferred(ctx Ctx) {
	mut c := ctx
	c.m = ctx.m.clone()
	defer {
		c.m[17] = 17 // { dg-error "aliases mutable data" }
	}
	c = ctx
}

fn main() {
}
