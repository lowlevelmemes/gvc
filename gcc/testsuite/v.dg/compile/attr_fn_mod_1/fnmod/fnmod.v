module fnmod

@[attribute]
pub struct Route {
	path  string
	count int
}

@[Route('route-attr-xyzzy', count: 9)]
pub fn tagged() {}

@[deprecated: 'plain-attr-xyzzy']
pub fn plain() {}
