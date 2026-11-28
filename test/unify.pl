p(1).
p(2).

last(X, Y) :- X = Y.

middle(X, Y, Z) :- X = f(Y), Z = Y.

pair(X-Y, X, Y).

call1(G) :- '$call'(G).

?- X = a.
?- a = a.
?- a = b.
?- X = Y.
?- X = Y, Y = 3.
?- f(X, b) = f(a, Y).
?- f(X, X) = f(a, b).
?- [H|T] = [1, 2, 3].
?- X = f(Y), Y = g(Z), Z = 1.
?- f(a) = g(a).
?- f(a) = f(a, b).
?- 1 = 1.
?- [] = [].
?- [] = [a].
?- X = [1, 2], X = [A|B].
?- last(X, f(1)).
?- middle(X, Y, 1).
?- p(X), X = 2.
?- X = 1, p(X).
?- X = 3, p(X).
?- '$call'(X = 1).
?- pair(P, a, b), P = A-B.
?- call1(X = f(Y)), Y = 2.
