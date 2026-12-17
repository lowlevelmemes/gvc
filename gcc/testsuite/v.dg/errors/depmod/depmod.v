module depmod

@[deprecated: 'use g']
pub fn f() {}

@[deprecated]
pub fn f_plain() {}

@[deprecated: 'past'; deprecated_after: '2020-01-01']
pub fn f_past() {}

@[deprecated(msg: 'future', after: '2999-01-01')]
pub fn f_future() {}

@[deprecated('call style')]
pub fn f_call() {}

pub struct S {
pub:
	a int
	d int @[deprecated: 'use a']
}

@[deprecated: 'use S']
pub struct OldS {
pub:
	x int
}

@[deprecated: 'use m']
pub fn (s S) old_m() {}

@[deprecated: 'use S.make']
pub fn S.old_new() S {
	return S{}
}

@[deprecated: 'use c2']
pub const c = 1
