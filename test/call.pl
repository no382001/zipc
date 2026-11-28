colour(red).
colour(green).

hello.

first(X) :- colour(X), !.

call1(G) :- '$call'(G).

twice(G) :- '$call'(G), '$call'(G).

?- '$call'(colour(X)).
?- '$call'('$call'(colour(X))).
?- call1(hello).
?- call1(colour(X)).
?- call1(first(X)).
?- call1(colour(X)), !.
?- call1(colour(blue)).
?- call1('$call'(colour(X))).
?- call1(call1(colour(X))).
?- call1(atom_codes(A, [0'o, 0'k])).
?- twice(colour(green)).
?- twice(colour(X)).
