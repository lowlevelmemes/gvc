// As with the official compiler and as V's documentation has it, a copy of
// an immutable value shares its maps, but once a map field of it is
// replaced with a clone, writing into the entries of that field, in the
// code after it, no longer reaches the original.
struct Ctx {
mut:
	m map[int]int
}

fn widened(ctx Ctx, widen bool) int {
	if widen {
		mut c := ctx
		c.m = ctx.m.clone()
		println(c.m.len)
		c.m[1] = 10
		if c.m.len > 0 {
			c.m[2] = 20
		}
		return c.m.len
	}
	return ctx.m.len
}

fn in_loop(ctx Ctx) int {
	mut total := 0
	mut c := ctx
	for i in 0 .. 2 {
		c.m = ctx.m.clone()
		c.m[i + 5] = i
		total += c.m.len
		c = ctx
	}
	return total
}

fn own_field(ctx Ctx) int {
	mut c := ctx
	c.m = c.m.clone()
	c.m[3] = 3
	return c.m.len
}

fn main() {
	mut ctx := Ctx{}
	ctx.m[0] = 1
	println(widened(ctx, true))
	println(widened(ctx, false))
	println(in_loop(ctx))
	println(own_field(ctx))
	println(ctx.m)
}

// { dg-output-file "map-field-clone-1.out" }
