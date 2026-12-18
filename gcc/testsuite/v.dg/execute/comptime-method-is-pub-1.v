// { dg-output-file "comptime-method-is-pub-1.out" }
// Whether reflected methods are public.
struct Foo {}

pub fn (f Foo) a() {}

fn (f Foo) b() {}

fn main() {
	$for m in Foo.methods {
		println(m.is_pub)
		$if m.is_pub {
			println('${m.name} pub')
		} $else {
			println('${m.name} private')
		}
	}
}
