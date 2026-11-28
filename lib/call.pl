'$call_control'(G) :- '$choice'(B), '$body'(G, B).

'$call_body'(G, B) :- '$callable'(G), '$body'(G, B).

'$body'((A, C), B) :- !, '$call_body'(A, B), '$call_body'(C, B).
'$body'((C -> T ; E), B) :- !, '$if'(C, T, E, B).
'$body'((A ; C), B) :- !, '$or'(A, C, B).
'$body'((C -> T), B) :- !, '$if'(C, T, fail, B).
'$body'(\+ G, _) :- !, '$not'(G).
'$body'(!, B) :- !, '$cut_to'(B).
'$body'(true, _) :- !.
'$body'(fail, _) :- !, fail.
'$body'(G, _) :- '$call'(G).

'$if'(C, T, _, B) :- '$choice'(B1), '$call_body'(C, B1), !, '$call_body'(T, B).
'$if'(_, _, E, B) :- '$call_body'(E, B).

'$or'(A, _, B) :- '$call_body'(A, B).
'$or'(_, C, B) :- '$call_body'(C, B).

'$not'(G) :- '$choice'(B), '$call_body'(G, B), !, fail.
'$not'(_).
