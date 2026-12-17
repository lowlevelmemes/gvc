// The symbols of the module main take its prefix, as those of any module
// do, but are otherwise named as the official V compiler names them.
@[has_globals]
module main

struct St {
	x int
}

enum En {
	a
}

struct Box[T] {
	v T
}

fn (s St) meth() int {
	return s.x
}

fn (e En) em() int {
	return int(e)
}

fn St.stat() St {
	return St{}
}

fn (a St) + (b St) St {
	return St{a.x + b.x}
}

fn (b Box[T]) bm() T {
	return b.v
}

fn gen[T](x T) T {
	return x
}

fn helper() {}

fn signed() {}

@[export: 'my_export']
fn exported() {}

const c_arr = [1, 2]

__global (
	gl int
)

fn main() {
	s := St{}
	_ = s.meth()
	_ = En.a.em()
	_ = St.stat()
	_ = s + s
	_ = Box[int]{}.bm()
	_ = gen[int](1)
	_ = gen[St](s)
	helper()
	signed()
	exported()
	_ = c_arr
	gl = 1
}

// { dg-final { scan-assembler "main__St__meth:" } }
// { dg-final { scan-assembler "main__En_em:" } }
// { dg-final { scan-assembler "main__St__static__stat:" } }
// { dg-final { scan-assembler "__internal_symbol_op_main__St__plus:" } }
// { dg-final { scan-assembler "main__Box_int__bm:" } }
// { dg-final { scan-assembler "main__gen_T_v_int:" } }
// { dg-final { scan-assembler "main__gen_T_main__St:" } }
// { dg-final { scan-assembler "main__helper:" } }
// { dg-final { scan-assembler "main__signed:" } }
// { dg-final { scan-assembler "\\.set\[ \t\]+main__exported,\[ \t\]*my_export" } }
// { dg-final { scan-assembler "main__c_arr" } }
// { dg-final { scan-assembler "main__gl:" } }
