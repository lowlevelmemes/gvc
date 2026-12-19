// { dg-do run }
// As with the official compiler, the brace of a struct literal may be on the
// line after the type, and the arguments of a call in the initializer of a
// constant on the line after the function.

// vfmt off
struct Address
{
	street string
	zip int
}

fn f(a int) int
{
	return a * 2
}

fn mk(z int) &Address
{
	return &Address
	{
		zip: z
	}
}

fn val(z int) Address
{
	return Address
	{
		zip: z
	}
}

fn opts(z int) ?Address
{
	a := Address
	{
		zip: z
	}
	return a
}

interface Iz
{
	zip int
}

enum En
{
	a
	b
}

const x = f
	(4)
const y = Address
	{
		zip: 3
	}
const z = [1, 2]
	.len

fn (a Address) m() int
{
	return a.zip
}

fn main()
{
	println('${x} ${y.zip} ${z}')
	println(mk(3).zip)
	println(val(4).m())
	println(opts(5)?.zip)
	println(En.b)
}

// { dg-output-file "newline-brace-1.out" }
