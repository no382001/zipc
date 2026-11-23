mk(N, N) :- !.
mk(I, N) :- number_codes(I, Cs), atom_codes(_, [0'a|Cs]), I1 is I + 1, mk(I1, N).

name(I, A) :- number_codes(I, Cs), atom_codes(A, [0'x|Cs]).

same(X, X).

codes(A, L) :- atom_codes(A, L).

p(A) :- atom_codes(A, [0'x]).
p(y).

?- atom_codes(abc, L).
?- atom_codes(A, [0'h, 0'i]).
?- atom_codes(A, [0'a, 0'b, 0'c]), same(A, abc).
?- atom_codes(A, []).
?- atom_codes([], L).
?- atom_codes('hello world', L).
?- atom_codes(A, [0'é, 0'λ]), atom_codes(A, L).
?- atom_codes(abc, [0'a|T]).
?- atom_codes(abc, [0'a, 0'b, 0'd]).
?- name(42, A).
?- name(42, A), name(42, B), same(A, B).
?- name(42, x42).
?- name(-7, A).
?- mk(0, 100), atom_codes(A, [0'a, 0'9, 0'9]).
?- number_codes(N, [0'1, 0'2, 0'3]).
?- number_codes(N, [0' , 0'-, 0'4, 0'5]).
?- number_codes(N, [0'0, 0'x, 0'1, 0'F]).
?- number_codes(N, [0'0, 39, 0'a]).
?- number_codes(N, [0'0, 0'b, 0'1, 0'0, 0'1]).
?- number_codes(0, L).
?- number_codes(-1234567, L).
?- number_codes(12, [0'1, 0'2]).
?- number_codes(12, [0'0, 0'1, 0'2]).
?- number_codes(12, [0'1, 0'3]).
?- codes(A, [0'o, 0'k]).
?- p(A).
