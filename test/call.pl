colour(red).
colour(green).

hello.

first(X) :- colour(X), !.

last(X) :- '$call'(colour(X)).

twice(G) :- '$call'(G), '$call'(G).

?- '$call'(hello).
?- '$call'(colour(X)).
?- '$call'(first(X)).
?- last(X).
?- '$call'(colour(X)), !.
?- twice(colour(green)).
?- '$call'(colour(blue)).
?- '$call'('$call'(colour(X))).
?- '$call'(atom_codes(A, [0'o, 0'k])).
?- twice(colour(X)).
