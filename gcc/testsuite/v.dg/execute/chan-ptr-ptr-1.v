// { dg-output-file "chan-ptr-ptr-1.out" }
// Channels of references to references.
fn main() {
	mut value := 5
	mut pointer := &value
	pointers := chan &&int{cap: 1}
	pointers <- &pointer
	got := <-pointers
	println(**got)
	println(pointers.cap)
}
