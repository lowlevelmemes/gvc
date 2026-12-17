// The symbols of other modules are named as the official V compiler names
// them: methods of enums with one underscore, operators with an internal
// prefix, and generic instances with their type arguments.
module main

import mangmod

fn main() {
	s := mangmod.St{}
	_ = mangmod.En.a.em()
	_ = s + s
	b := mangmod.Box[u8]{}
	_ = b.bm()
	_ = b.gm[u16](u16(1))
	_ = mangmod.gen[&mangmod.St](&s)
	_ = mangmod.gen[[]int]([1])
	mangmod.plain()
	h := mangmod.gen[u32]
	_ = h(u32(1))
}

// { dg-final { scan-assembler "mangmod__En_em" } }
// { dg-final { scan-assembler "__internal_symbol_op_mangmod__St__plus" } }
// { dg-final { scan-assembler "mangmod__Box_u8__bm" } }
// { dg-final { scan-assembler "mangmod__Box_u16__u8__gm" } }
// { dg-final { scan-assembler "mangmod__gen_T_ptr_mangmod__St" } }
// { dg-final { scan-assembler "mangmod__gen_T_Array_int" } }
// { dg-final { scan-assembler "mangmod__plain" } }
// { dg-final { scan-assembler "mangmod__gen_T_u32" } }
