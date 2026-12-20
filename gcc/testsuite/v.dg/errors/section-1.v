// { dg-do compile { target *-*-linux* *-*-*bsd* } }
// What the loader runs or maps read-only is not for the functions and globals
// of safe code.

@[_linker_section: '.init_array']
__global start = u64(0x1234) // { dg-error "section '.init_array' is not one for globals" }

@[_linker_section: '.text.x']
__global code = u64(0x1234) // { dg-error "section '.text.x' is not one for globals" }

@[_linker_section: '.init_array']
__global marked = unsafe { u64(0x1234) }

@[_linker_section: '.requests']
__global request = u64(0x1234)

@[_linker_section: '.data.mine']
__global mine = u64(0x1234)

@[section: '.init_array.5']
fn first() { // { dg-error "section '.init_array.5' is not one for functions" }
}

@[section: '.data']
fn second() { // { dg-error "section '.data' is not one for functions" }
}

@[section: '.text.third']
fn third() {
}

@[section: '.fini_array'; unsafe]
fn fourth() {
}

fn main() {
}
