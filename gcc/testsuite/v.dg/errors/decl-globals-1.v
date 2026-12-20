// A global is declared once.
// { dg-do compile }

__global shown = 1
__global shown = 2 // { dg-error "redefinition of global 'shown'" }

fn main() {
}
