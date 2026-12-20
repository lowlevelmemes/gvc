// What is wrong with a function is an error whether something calls it or not.
// { dg-do compile }

struct Point {
	x    int
	show fn () = unsafe { nil } // { dg-error "type 'Point' has both field and method named 'show'" }
}

type Byte = u8

@[flag]
enum Flags {
	a
	b
}

enum Plain {
	a
}

interface Speaker {
	speak()
}

fn (s Speaker) speak() { // { dg-error "interface 'Speaker' cannot implement its own interface method 'speak'" }
}

fn (p Point) show() {
}

fn (p Point) str(x int) int { // { dg-error "'.str..' methods should have 0 arguments" }
	// { dg-error "'.str..' methods should return 'string'" "" { target *-*-* } .-1 }
	return x
}

@[unsafe]
fn (p &Point) free() int { // { dg-error "'.free..' methods should not have a return type" }
	return 1
}

fn (p Point) == (q Point) int { // { dg-error "operator '==' must return 'bool'" }
	return 1
}

fn (p Point) < (q &Point) bool { // { dg-error "the receiver type 'Point' should be the same type as the operand '&Point'" }
	return true
}

fn (p Point) + (q int) Point { // { dg-error "expected 'Point' not 'int': both operands must be the same type" }
	return p
}

fn (p Point) - (q Point) ?Point { // { dg-error "return type cannot be Option or Result" }
	return p
}

fn (a Byte) * (b Byte) int { // { dg-error "operator '.' methods on primitive aliases should return 'Byte'" }
	return 1
}

fn (a Plain) + (b Plain) Plain { // { dg-error "operator methods are only allowed for struct and type alias" }
	return a
}

fn (f Flags) has(g Flags) bool { // { dg-error "duplicate method 'has': every flag enum has one" }
	return true
}

fn (l []int) total() int { // { dg-error "cannot define new methods on non-local type '..int'" }
	return l.len
}

fn (l []Point) total() int {
	return l.len
}

fn (n int) twice() int { // { dg-error "cannot define new methods on non-local type 'int'" }
	return n * 2
}

fn (p ?Point) get() int { // { dg-error "option types cannot have methods" }
	return 1
}

fn twice(a int, a int) { // { dg-error "redefinition of parameter 'a'" }
}

fn unnamed(int) { // { dg-error "functions with type only parameters cannot have bodies" }
}

fn failing(x !int) { // { dg-error "result type arguments are not supported" }
}

fn rest(x ...int, y int) { // { dg-error "cannot use '...' .variadic. with non-final parameter 'x'" }
}

fn generic[A, A](x A) { // { dg-error "duplicated generic parameter 'A'" }
}

fn lower[a](x a) { // { dg-error "generic parameter needs to be uppercase, not 'a'" }
}

fn long[Abc](x Abc) { // { dg-error "generic parameter name needs to be exactly one letter, not 'Abc'" }
}

@[export]
fn exported() { // { dg-error "missing argument for '@.export.' attribute" "" { target *-*-* } .-1 }
}

@[export: 'a.b']
fn misnamed() { // { dg-error "export name 'a.b' should be a valid identifier for 'misnamed'" "" { target *-*-* } .-1 }
}

@[inline; inline] // { dg-error "duplicate attribute 'inline'" }
fn doubled() {
}

fn C.strlen(s &char) int { // { dg-error "interop functions cannot have a body" }
	return 1
}

fn exit(code int) { // { dg-error "cannot redefine builtin public function 'exit'" }
}

fn sizeof() { // { dg-error "cannot redefine builtin function 'sizeof'" }
}

fn pair() (int, int) {
	return 1, 2
}

const both = pair() // { dg-error "const declarations do not support multiple return values" }

fn main() int { // { dg-error "function 'main' cannot return values" }
	println(both)
	return 1
}
