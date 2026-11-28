app([], L, L).
app([H|T], L, [H|R]) :- '$call'(app(T, L, R)).

nrev([], []).
nrev([H|T], R) :- '$call'(nrev(T, RT)), '$call'(app(RT, [H], R)).

range(N, N, [N]) :- !.
range(I, N, [I|T]) :- I < N, I1 is I + 1, range(I1, N, T).

times(N) :- N > 0.
times(N) :- N > 1, N1 is N - 1, times(N1).

main(N) :- times(N), range(1, 300, L), '$call'(nrev(L, _)), fail.
main(_).

?- main(200).
