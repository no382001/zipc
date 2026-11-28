:- module(control, [expand_clauses/2, expand_query/5]).

:- use_module(library(lists)).
:- use_module(library(format)).

% A branch cuts its clause with '$cut_to'/1, to the clause's '$cut_barrier'/1.

%% expand_clauses(+Clauses0, -Clauses) is det.
%  Clauses are Clauses0, as Clause-VariableNames, with each control construct
%  replaced by a call, followed by the clauses of the procedures called.
expand_clauses(Cs0, Cs) :-
    expand_pairs(Cs0, Mains, Auxes, 0),
    append(Auxes, Aux),
    no_names(Aux, AuxPairs),
    append(Mains, AuxPairs, Cs).

no_names([], []).
no_names([C|Cs], [C-[]|Ps]) :- no_names(Cs, Ps).

expand_pairs([], [], [], _).
expand_pairs([P0|Ps0], [P|Ps], [A|As], N0) :-
    expand_pair(P0, P, A, N0, N),
    expand_pairs(Ps0, Ps, As, N).

expand_pair(C0-VNs, C-VNs, Aux, N0, N) :-
    (   C0 = (H :- B0) -> true ; H = C0, B0 = true ),
    functor(H, F, A),
    phrase(format_("$~a/~d#", [F, A]), Base),
    expand_body(H, B0, B, Base, N0, N, Aux),
    (   B0 == B -> C = C0 ; B == true -> C = H ; C = (H :- B) ).

%% expand_query(+Goal0, +Named, +Base, -Goal, -Aux) is det.
%  As expand_clauses/2 for the query Goal0, whose variables Named the VM
%  prints. Base, as chars, starts the names of the procedures in Aux.
expand_query(G0, Named, Base, G, Aux) :-
    expand_body(Named, G0, G, Base, 0, _, Aux).

expand_body(H, B0, B, Base, N0, N, Aux) :-
    conj_list(B0, Gs0),
    (   member(G, Gs0), construct(G), has_cut(G)
    ->  construct_cuts_to(Gs0, Bv, Gs1),
        Gs2 = ['$cut_barrier'(Bv)|Gs1]
    ;   Gs2 = Gs0
    ),
    expand_goals(Gs2, H, [], Gs, Base, N0, N, Aux),
    list_conj(Gs, B).

construct_cuts_to([], _, []).
construct_cuts_to([G0|Gs0], Bv, [G|Gs]) :-
    ( construct(G0) -> cuts_to(Bv, G0, G) ; G = G0 ),
    construct_cuts_to(Gs0, Bv, Gs).

expand_goals([], _, _, [], _, N, N, []).
expand_goals([G0|Gs0], H, Done, [G|Gs], Base, N0, N, Aux) :-
    (   construct(G0)
    ->  term_variables(H-Done-Gs0, Outside),
        aux(G0, Outside, G, Base, N0, N1, Aux1)
    ;   G = G0, N1 = N0, Aux1 = []
    ),
    expand_goals(Gs0, H, [G0|Done], Gs, Base, N1, N, Aux2),
    append(Aux1, Aux2, Aux).

% Its own clauses come first, so that a procedure's clauses stay together.
aux(G0, Outside, Call, Base, N0, N, Clauses) :-
    N1 is N0 + 1,
    phrase(format_("~s~d", [Base, N1]), Cs),
    atom_chars(Name, Cs),
    term_variables(G0, Vs),
    shared(Vs, Outside, Shared),
    Call =.. [Name|Shared],
    branches(G0, Bodies),
    aux_clauses(Bodies, Call, Base, N1, N, Own, Nested),
    append([Own|Nested], Clauses).

shared([], _, []).
shared([V|Vs], Outside, Shared) :-
    (   member(W, Outside), W == V -> Shared = [V|Shared1] ; Shared = Shared1 ),
    shared(Vs, Outside, Shared1).

aux_clauses([], _, _, N, N, [], []).
aux_clauses([Bd0|Bds], Call, Base, N0, N, [Cl|Cls], [Ns|Nss]) :-
    copy_term(Call-Bd0, Hd-Bd1),
    expand_body(Hd, Bd1, Bd, Base, N0, N1, Ns),
    ( Bd == true -> Cl = Hd ; Cl = (Hd :- Bd) ),
    aux_clauses(Bds, Call, Base, N1, N, Cls, Nss).

% A cut in a condition or under \+ is local to it, so such a goal is called.
branches((C -> T ; E), [(C1, !, T), E]) :- !, local_cuts(C, C1).
branches((A ; B), Bs) :- !, disjuncts((A ; B), Bs).
branches((C -> T), [(C1, !, T)]) :- !, local_cuts(C, C1).
branches(\+ G, [(G1, !, fail), true]) :- !, local_cuts(G, G1).
branches(call(G), [G]) :- !.
branches('$call'(G), [G]).

local_cuts(G, G1) :- ( has_cut(G) -> G1 = call(G) ; G1 = G ).

disjuncts(G, Bs) :-
    (   nonvar(G), G = (A ; B), \+ ( nonvar(A), A = (_ -> _) )
    ->  Bs = [A|Bs1], disjuncts(B, Bs1)
    ;   Bs = [G]
    ).

construct(G) :- nonvar(G), construct_(G).

construct_((_ ; _)).
construct_((_ -> _)).
construct_(\+ _).
construct_(call(G)) :- called(G).
construct_('$call'(G)) :- called(G).

called(G) :- nonvar(G), ( G == ! ; G = (_, _) ; construct(G) ).

% A cut in a condition does not count: it is local to the condition.
has_cut(G) :- nonvar(G), has_cut_(G).

has_cut_(!).
has_cut_((A, B)) :- ( has_cut(A) -> true ; has_cut(B) ).
has_cut_((A ; B)) :-
    (   nonvar(A), A = (_ -> T) -> ( has_cut(T) -> true ; has_cut(B) )
    ;   has_cut(A) -> true
    ;   has_cut(B)
    ).
has_cut_((_ -> T)) :- has_cut(T).

cuts_to(_, G, G) :- var(G), !.
cuts_to(Bv, !, '$cut_to'(Bv)) :- !.
cuts_to(Bv, (A0, B0), (A, B)) :- !, cuts_to(Bv, A0, A), cuts_to(Bv, B0, B).
cuts_to(Bv, (C -> T0 ; E0), (C -> T ; E)) :- !, cuts_to(Bv, T0, T), cuts_to(Bv, E0, E).
cuts_to(Bv, (A0 ; B0), (A ; B)) :- !, cuts_to(Bv, A0, A), cuts_to(Bv, B0, B).
cuts_to(Bv, (C -> T0), (C -> T)) :- !, cuts_to(Bv, T0, T).
cuts_to(_, G, G).

conj_list(G, Gs) :-
    (   nonvar(G), G = (A, B) -> conj_list(A, As), conj_list(B, Bs), append(As, Bs, Gs)
    ;   G == true -> Gs = []
    ;   Gs = [G]
    ).

list_conj([], true).
list_conj([G], G) :- !.
list_conj([G|Gs], (G, C)) :- list_conj(Gs, C).

?- expand_clauses([(p(X) :- (q(X) -> r ; s))-[]], Cs).
   Cs = [(p(X) :- '$p/1#1'(X))-[],
         ('$p/1#1'(A) :- q(A), !, r)-[],
         ('$p/1#1'(_) :- s)-[]].
?- expand_clauses([(p(X) :- (q(X), ! ; r))-[]], Cs).
   Cs = [(p(X) :- '$cut_barrier'(B), '$p/1#1'(X, B))-[],
         ('$p/1#1'(C, D) :- q(C), '$cut_to'(D))-[],
         ('$p/1#1'(_, _) :- r)-[]].
?- expand_clauses([(p :- \+ (q, !))-[]], Cs).
   Cs = [(p :- '$p/0#1')-[],
         ('$p/0#1' :- '$p/0#2', !, fail)-[],
         '$p/0#1'-[],
         ('$p/0#2' :- q, !)-[]].
?- expand_clauses([(p(X) :- q(X))-[]], Cs).
   Cs = [(p(X) :- q(X))-[]].
