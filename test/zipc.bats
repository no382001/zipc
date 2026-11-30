#!/usr/bin/env bats
# Run with `make test`, which builds build/zip and build/gen/gen.pl first.
# `make sanitize` runs them with ZIP=build/zip-san.

bats_require_minimum_version 1.5.0

setup() {
    ROOT=$(cd "$BATS_TEST_DIRNAME/.." && pwd)
    ZIPC="$ROOT/zipc"
    export ZIP=${ZIP:-$ROOT/build/zip}
    T=$BATS_TEST_TMPDIR
}

run_program() {
    local expected
    expected=$(cat)
    run --separate-stderr "$ZIPC" -r "$ROOT/test/$1.pl"
    [ "$status" -eq 0 ]
    diff -u <(echo "$expected") <(echo "$output")
}

@test "concat runs" {
    run_program concat <<'EOF'
?- concatenate([1,2],[3],Z).
   Z = [1,2,3].
?- concatenate(X,Y,[1,2,3]).
   X = [], Y = [1,2,3]
;  X = [1], Y = [2,3]
;  X = [1,2], Y = [3]
;  X = [1,2,3], Y = []
;  false.
?- concatenate([1],[2],[1,3]).
   false.
EOF
}

@test "concat compiles to the same image as the hand-written code" {
    "$ZIPC" "$ROOT/test/concat.pl" "$T/c.bin"
    "$ZIPC" -a "$ROOT/test/concat.asm.pl" "$T/a.bin"
    cmp "$T/c.bin" "$T/a.bin"
}

@test "atoms run" {
    run_program atoms <<'EOF'
?- colour(red).
   true.
?- colour(C).
   C = red
;  C = green
;  C = blue.
?- colour(purple).
   false.
?- colour(1).
   false.
?- complement(blue,X).
   X = orange.
?- pair(X,Y).
   X = red, Y = green
;  X = green, Y = red
;  X = blue, Y = orange.
?- first([a,b,c],X).
   X = a.
?- first(L,a).
   L = [a|_G1].
?- first(['hello world'],X).
   X = 'hello world'.
?- first([[]],X).
   X = [].
?- first([[]],[]).
   true.
EOF
}

@test "atoms are quoted as writeq quotes them" {
    cat > "$T/q.pl" <<'EOF'
q(['A', 'don''t', +, '+a', ;, '', 'a\\b', 'tab\there', !, {}, ',', '|', '.', '..', aB_9, '_x', '1a', 'a\nb']).
?- q(X).
EOF
    run --separate-stderr "$ZIPC" -r "$T/q.pl"
    [ "$status" -eq 0 ]
    [ "${lines[1]}" = "   X = ['A','don\\'t',+,'+a',;,'','a\\\\b','tab\\there',!,{},',','|','.',..,aB_9,'_x','1a','a\\nb']." ]
}

@test "nrev runs" {
    run_program nrev <<'EOF'
?- nrev([],R).
   R = [].
?- nrev([1,2,3],R).
   R = [3,2,1].
?- nrev([1,2],[1,2]).
   false.
EOF
}

@test "a query with several goals backtracks into each" {
    cat > "$T/q.pl" <<EOF
:- consult('$ROOT/test/concat').
?- concatenate(X,Y,[1,2]), concatenate(Y,X,Z).
EOF
    run --separate-stderr "$ZIPC" -r "$T/q.pl"
    [ "$status" -eq 0 ]
    diff -u - <(echo "$output") <<'EOF'
?- concatenate(X,Y,[1,2]),concatenate(Y,X,Z).
   X = [], Y = [1,2], Z = [1,2]
;  X = [1], Y = [2], Z = [2,1]
;  X = [1,2], Y = [], Z = [1,2]
;  false.
EOF
}

@test "anonymous variables in heads and bodies" {
    cat > "$T/v.pl" <<'EOF'
first([X|_], X).
g(_, 1).
h(R) :- g(_, R).
?- first([1,2], X).
?- first(L, 1).
?- h(R).
EOF
    run --separate-stderr "$ZIPC" -r "$T/v.pl"
    [ "$status" -eq 0 ]
    diff -u - <(echo "$output") <<'EOF'
?- first([1,2],X).
   X = 1.
?- first(L,1).
   L = [1|_G1].
?- h(R).
   R = 1.
EOF
}

@test "steps go to stderr, not stdout" {
    run --separate-stderr "$ZIPC" "$ROOT/test/concat.pl" "$T/c.bin"
    [ "$status" -eq 0 ]
    [ -z "$output" ]
    [[ "$stderr" == *"read      $ROOT/test/concat.pl"* ]]
    [[ "$stderr" == *"compile   2 clauses, 3 queries"* ]]
    [[ "$stderr" == *"write     $T/c.bin"* ]]
}

@test "-d prints the code of each procedure and query" {
    run --separate-stderr "$ZIPC" -d "$ROOT/test/concat.pl"
    [ "$status" -eq 0 ]
    [[ "$output" == *"concatenate/3"* ]]
    [[ "$output" == *"?- concatenate([1,2],[3],Z)."* ]]
    [[ "$stderr" == *"compile   2 clauses, 3 queries"* ]]
}

@test "-r compiles, then runs on the VM" {
    run --separate-stderr "$ZIPC" -r "$ROOT/test/concat.pl"
    [ "$status" -eq 0 ]
    [[ "$stderr" == *"write     "* ]]
    [[ "$stderr" == *"run       $ROOT/test/concat.pl"* ]]
    [[ "$output" == "?- concatenate([1,2],[3],Z)."* ]]
}

@test "-r with IMAGE keeps the image" {
    run --separate-stderr "$ZIPC" -r "$ROOT/test/concat.pl" "$T/c.bin"
    [ "$status" -eq 0 ]
    [ -s "$T/c.bin" ]
}

@test "-r does not run when compiling fails" {
    printf 'f :- g.\n?- f.\n' > "$T/u.pl"
    run --separate-stderr "$ZIPC" -r "$T/u.pl"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"it calls g/0, which is neither defined nor built in"* ]]
    [[ "$stderr" != *"run       "* ]]
    [ -z "$output" ]
}

@test "-r uses the VM in ZIP" {
    ZIP=/nonexistent run "$ZIPC" -r "$ROOT/test/concat.pl"
    [ "$status" -eq 1 ]
    [[ "$output" == *"no VM at /nonexistent"* ]]
}

@test "-ar runs hand-written code" {
    run --separate-stderr "$ZIPC" -ar "$ROOT/test/concat.asm.pl"
    [ "$status" -eq 0 ]
    [[ "$output" == "?- concatenate([1,2],[3],Z)."* ]]
}

@test "-dr lists, then runs, reading the file once" {
    run --separate-stderr "$ZIPC" -dr "$ROOT/test/concat.pl"
    [ "$status" -eq 0 ]
    [[ "$output" == "concatenate/3"* ]]
    [[ "$output" == *"   Z = [1,2,3]."* ]]
    [ "$(grep -c 'read  ' <<< "$stderr")" -eq 1 ]
}

@test "chained and separate flags are the same" {
    run --separate-stderr "$ZIPC" -dr "$ROOT/test/concat.pl"
    local chained=$output
    run --separate-stderr "$ZIPC" -d -r "$ROOT/test/concat.pl"
    [ "$output" = "$chained" ]
}

@test "-d with IMAGE lists and writes" {
    run --separate-stderr "$ZIPC" -d "$ROOT/test/concat.pl" "$T/c.bin"
    [ "$status" -eq 0 ]
    [[ "$output" == "concatenate/3"* ]]
    [ -s "$T/c.bin" ]
}

@test "usage errors" {
    for args in "" "$ROOT/test/concat.pl" "-x $ROOT/test/concat.pl" "-ad $ROOT/test/concat.asm.pl" "-r"; do
        run $ZIPC $args
        [ "$status" -eq 2 ]
        [[ "$output" == usage:* ]]
    done
}

@test "an error writing the image is not a usage error" {
    # 256 constants in one clause: more than a byte can index
    echo "p([$(seq -s, 1000 1255)])." > "$T/many.pl"
    run --separate-stderr "$ZIPC" "$T/many.pl" "$T/many.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"domain_error(byte,256)"* ]]
    [[ "$stderr" != *usage:* ]]
}

@test "a query longer than 255 bytes runs" {
    local list
    list=$(seq -s, 1 100)
    printf 'p([%s]).\n?- p([%s]).\n' "$list" "$list" > "$T/long.pl"
    run --separate-stderr "$ZIPC" -r "$T/long.pl"
    [ "$status" -eq 0 ]
    [ "$output" = "$(printf -- '?- p([%s]).\n   true.' "$list")" ]
}

@test "-h prints the usage made from the specs" {
    run --separate-stderr "$ZIPC" -h
    [ "$status" -eq 0 ]
    [[ "${lines[0]}" == "usage: zipc [-adrh] [--color] FILE [IMAGE]" ]]
    [[ "$output" == *"-r, --run"* ]]
    [[ "$output" == *"    --color"* ]]
}

@test "long flags work the same as short ones" {
    run --separate-stderr "$ZIPC" -dr "$ROOT/test/concat.pl"
    local short=$output
    run --separate-stderr "$ZIPC" --dump --run "$ROOT/test/concat.pl"
    [ "$status" -eq 0 ]
    [ "$output" = "$short" ]
}

@test "unknown options are named" {
    run "$ZIPC" --nope "$ROOT/test/concat.pl"
    [ "$status" -eq 2 ]
    [[ "$output" == *"zipc: unknown option --nope"* ]]
}

@test "consult takes the clauses but not the queries" {
    cat > "$T/lib.pl" <<'EOF'
p(1).
?- p(X).
EOF
    cat > "$T/main.pl" <<'EOF'
:- consult(lib).
?- p(1).
EOF
    run --separate-stderr "$ZIPC" -d "$T/main.pl"
    [ "$status" -eq 0 ]
    [[ "$stderr" == *"consult   $T/lib.pl"* ]]
    [[ "$stderr" == *"compile   1 clauses, 1 queries"* ]]
}

@test "consult resolves relative to the consulting file, .pl optional" {
    run "$ZIPC" -d "$ROOT/test/nrev.pl"
    [[ "$output" == *"consult   $ROOT/test/concat.pl"* ]]
}

@test "consult takes an absolute path" {
    echo ":- consult('$ROOT/test/concat.pl')." > "$T/abs.pl"
    echo "?- concatenate([1],[2],X)." >> "$T/abs.pl"
    run --separate-stderr "$ZIPC" -r "$T/abs.pl"
    [ "$output" = "$(printf '?- concatenate([1],[2],X).\n   X = [1,2].')" ]
}

@test "consult reads each file once, even in a cycle" {
    echo ":- consult(b). p." > "$T/a.pl"
    echo ":- consult(a). q." > "$T/b.pl"
    run --separate-stderr "$ZIPC" -d "$T/a.pl"
    [ "$status" -eq 0 ]
    [[ "$stderr" == *"consult   $T/a.pl (already read)"* ]]
    [[ "$stderr" == *"compile   2 clauses, 0 queries"* ]]
}

@test "consult of a missing file fails" {
    echo ":- consult(nope)." > "$T/m.pl"
    run "$ZIPC" "$T/m.pl" "$T/m.bin"
    [ "$status" -eq 1 ]
    [[ "$output" == *existence_error* ]]
}

@test "other directives are rejected" {
    echo ":- dynamic(p/1)." > "$T/d.pl"
    run "$ZIPC" "$T/d.pl" "$T/d.bin"
    [ "$status" -eq 1 ]
    [[ "$output" == *"domain_error(directive"* ]]
}

@test "calls to undefined procedures are all listed with their callers" {
    printf 'f(X) :- g(X).\n?- h(1).\n?- f(1).\n' > "$T/u.pl"
    run --separate-stderr "$ZIPC" "$T/u.pl" "$T/u.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"zipc: cannot compile f/1: it calls g/1, which is neither defined nor built in"* ]]
    [[ "$stderr" == *"zipc: cannot compile ?- h(1): it calls h/1, which is neither defined nor built in"* ]]
    [[ "$stderr" != *"it calls f/1"* ]]
    [ ! -e "$T/u.bin" ]
}

@test "calls to undefined procedures in hand-written code are caught too" {
    cat > "$T/u.asm.pl" <<'EOF'
zip_query("g.", [], [argmode(8), call(g/0), halt]).
EOF
    run "$ZIPC" -a "$T/u.asm.pl" "$T/u.bin"
    [ "$status" -eq 1 ]
    [[ "$output" == *"zipc: cannot compile ?- g: it calls g/0, which is neither defined nor built in"* ]]
}

@test "call/2 is rejected by name" {
    printf 'p(1).\nq(X) :- call(p, X).\n' > "$T/c.pl"
    run --separate-stderr "$ZIPC" "$T/c.pl" "$T/c.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"call/2 is not supported yet: in q(A):-call(p,A)"* ]]
    [ ! -e "$T/c.bin" ]
}

@test "structures run" {
    run_program struct <<'EOF'
?- point(P).
   P = p(1,2)
;  P = p(3,4).
?- point(p(3,Y)).
   Y = 4.
?- point(p(5,A)).
   false.
?- x(p(7,8),X).
   X = 7.
?- shape(circle(C,R)).
   C = p(0,0), R = 5.
?- shape(S),area(S,A).
   S = circle(p(0,0),5), A = 15
;  S = square(p(1,1),2), A = 4.
?- same(f(X,b),f(a,Y)).
   X = a, Y = b.
?- same(f(X),g(X)).
   false.
?- same(f(a),[a]).
   false.
?- same([f(X)|T],[f(1),g(2)]).
   X = 1, T = [g(2)].
?- same(X,f(Y)),same(Y,'hello world'(g)).
   X = f('hello world'(g)), Y = 'hello world'(g).
?- solve(app(X,Y,[1,2])).
   X = [], Y = [1,2]
;  X = [1], Y = [2]
;  X = [1,2], Y = []
;  false.
?- solve(nrev([1,2,3],R)).
   R = [3,2,1]
;  false.
EOF
}

@test "cut and fail run" {
    run_program cut <<'EOF2'
?- first(X).
   X = red.
?- t(X).
   X = 1.
?- t(2).
   true.
?- p(X,Y).
   X = red, Y = red
;  X = red, Y = green
;  X = red, Y = blue.
?- q(X).
   X = red
;  X = yellow.
?- nope(red).
   false.
?- nope(1).
   true.
?- c.
   true.
?- f.
   false.
?- colour(X),!.
   X = red.
?- colour(X),fail.
   false.
EOF2
}

@test "arithmetic runs" {
    run_program arith <<'EOF2'
?- fib(10,F).
   F = 55.
?- range(298,302,L).
   L = [298,299,300,301,302].
?- X is 1+2-300.
   X = -297.
?- X is-7-1.
   X = -8.
?- 3 is 1+2.
   true.
?- 4 is 1+2.
   false.
?- a is 1.
   false.
?- five(X),X>=5,X=<5,X>4,X=:=5,X=\=6.
   X = 5.
?- five(X),X>5.
   false.
?- count(1).
   true.
EOF2
}

@test "arithmetic on an unbound or non-integer value is an error at run time" {
    printf 'inc(X, Y) :- Y is X + 1.\n?- inc(X, Y).\n' > "$T/u.pl"
    run --separate-stderr "$ZIPC" -r "$T/u.pl"
    [ "$status" -eq 1 ]
    [[ "$output" == *"error(instantiation_error,"* ]]
    printf 'inc(X, Y) :- Y is X + 1.\n?- inc(a, Y).\n' > "$T/t.pl"
    run --separate-stderr "$ZIPC" -r "$T/t.pl"
    [ "$status" -eq 1 ]
    [[ "$output" == *"error(type_error(evaluable,a/0),"* ]]
}

@test "unsupported arithmetic is rejected at compile time" {
    printf 'p(X) :- Y is X * 2, q(Y).\nq(_).\n' > "$T/m.pl"
    run --separate-stderr "$ZIPC" "$T/m.pl" "$T/m.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"arithmetic with (*)/2 is not supported yet"* ]]
    printf 'p(X) :- X is Y + 1.\n' > "$T/v.pl"
    run --separate-stderr "$ZIPC" "$T/v.pl" "$T/v.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"a variable in an arithmetic expression has no value yet"* ]]
}

@test "an integer an image cannot hold is rejected at compile time" {
    printf 'p(536870911).\n?- p(-536870912).\n' > "$T/i.pl"
    run --separate-stderr "$ZIPC" "$T/i.pl" "$T/i.bin"
    [ "$status" -eq 0 ]
    printf 'p(X) :- q([1, 536870912]), X = 1.\nq(_).\n' > "$T/c.pl"
    run --separate-stderr "$ZIPC" "$T/c.pl" "$T/c.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"zipc: 536870912 does not fit in 30 bits, the size of an integer in an image: in "* ]]
    [ ! -e "$T/c.bin" ]
    printf '?- X is -536870913 + 1.\n' > "$T/q.pl"
    run --separate-stderr "$ZIPC" "$T/q.pl" "$T/q.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"-536870913 does not fit in 30 bits"* ]]
    cat > "$T/a.asm.pl" <<'EOF2'
zip_query("p.", [], [argmode(8), pushconst(536870912), pop, halt]).
EOF2
    run "$ZIPC" -a "$T/a.asm.pl" "$T/a.bin"
    [ "$status" -eq 1 ]
    [[ "$output" == *"536870912 does not fit in 30 bits"* ]]
}

@test "integers outside 0..255 are constants" {
    printf 'n(300).\nn(-1).\n?- n(X).\n?- n(300).\n' > "$T/n.pl"
    run --separate-stderr "$ZIPC" -r "$T/n.pl"
    [ "$status" -eq 0 ]
    [ "$output" = "$(printf '?- n(X).\n   X = 300\n;  X = -1.\n?- n(300).\n   true.')" ]
}

@test "frame variables outlive neither their frame nor a backtrack" {
    run_program locals <<'EOF'
?- mk(X),clobber(10),same(X,f(Z)),same(Z,1).
   X = f(1), Z = 1.
?- mk(X),clobber(10).
   X = f(_G0).
?- older(X),clobber(10),same(X,5).
   X = 5.
?- older(X),clobber(10).
   X = _L8.
?- inside(X),clobber(10),same(X,g(1)).
   X = g(1).
?- down(X).
   X = 7.
?- pick(X),clobber(3).
   X = a
;  X = b.
?- id(X),id(Y),same(X,Y),clobber(5),same(Y,2).
   X = 2, Y = 2.
EOF
}

@test "a cut tidies the trail, but keeps what an older choice point undoes" {
    run_program trail <<'EOF'
?- fib(21,F).
   F = 10946.
?- c(X),k(X,Y).
   X = 1, Y = 1
;  X = 2, Y = 2.
EOF
}

@test "atom_codes/2 and number_codes/2 convert both ways" {
    run_program text <<'OUT'
?- atom_codes(abc,L).
   L = [97,98,99].
?- atom_codes(A,[104,105]).
   A = hi.
?- atom_codes(A,[97,98,99]),same(A,abc).
   A = abc.
?- atom_codes(A,[]).
   A = ''.
?- atom_codes([],L).
   L = [91,93].
?- atom_codes('hello world',L).
   L = [104,101,108,108,111,32,119,111,114,108,100].
?- atom_codes(A,[233,955]),atom_codes(A,L).
   A = 'éλ', L = [233,955].
?- atom_codes(abc,[97|T]).
   T = [98,99].
?- atom_codes(abc,[97,98,100]).
   false.
?- name(42,A).
   A = x42.
?- name(42,A),name(42,B),same(A,B).
   A = x42, B = x42.
?- name(42,x42).
   true.
?- name(-7,A).
   A = 'x-7'.
?- mk(0,100),atom_codes(A,[97,57,57]).
   A = a99.
?- number_codes(N,[49,50,51]).
   N = 123.
?- number_codes(N,[32,45,52,53]).
   N = -45.
?- number_codes(N,[48,120,49,70]).
   N = 31.
?- number_codes(N,[48,39,97]).
   N = 97.
?- number_codes(N,[48,98,49,48,49]).
   N = 5.
?- number_codes(0,L).
   L = [48].
?- number_codes(-1234567,L).
   L = [45,49,50,51,52,53,54,55].
?- number_codes(12,[49,50]).
   true.
?- number_codes(12,[48,49,50]).
   true.
?- number_codes(12,[49,51]).
   false.
?- codes(A,[111,107]).
   A = ok.
?- p(A).
   A = x
;  A = y.
OUT
}

@test "atom_codes/2 and number_codes/2 raise errors" {
    check() {
        printf '?- %s.\n' "$1" > "$T/e.pl"
        run --separate-stderr "$ZIPC" -r "$T/e.pl"
        [ "$status" -eq 1 ]
        [ "${lines[1]}" = "   error($2)." ]
    }
    check "number_codes(N, [0'1, 0'2, 0'a])" "syntax_error(illegal_number),number_codes/2"
    check "number_codes(N, [0'1, 0'., 0'5])" "syntax_error(illegal_number),number_codes/2"
    check "number_codes(N, [])" "syntax_error(illegal_number),number_codes/2"
    check "number_codes(N, [0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9, 0'9])" "evaluation_error(int_overflow),number_codes/2"
    check "number_codes(N, L)" "instantiation_error,number_codes/2"
    check "number_codes(a, L)" "type_error(number,a),number_codes/2"
    check "atom_codes(A, L)" "instantiation_error,atom_codes/2"
    check "atom_codes(A, [0'a|_])" "instantiation_error,atom_codes/2"
    check "atom_codes(1, L)" "type_error(atom,1),atom_codes/2"
    check "atom_codes(A, foo)" "type_error(list,foo),atom_codes/2"
    check "atom_codes(A, [a])" "type_error(integer,a),atom_codes/2"
    check "atom_codes(A, [0])" "representation_error(character_code),atom_codes/2"
}

@test "a built-in predicate cannot be defined" {
    printf 'atom_codes(a, []).\n' > "$T/b.pl"
    run --separate-stderr "$ZIPC" "$T/b.pl" "$T/b.bin"
    [ "$status" -eq 1 ]
    [[ "$stderr" == *"atom_codes/2 is a built-in predicate, it cannot be defined"* ]]
}

@test "\$call/1 calls the procedure a term names" {
    run_program call <<'OUT'
?- '$call'(colour(X)).
   X = red
;  X = green.
?- '$call'('$call'(colour(X))).
   X = red
;  X = green.
?- call1(hello).
   true.
?- call1(colour(X)).
   X = red
;  X = green.
?- call1(first(X)).
   X = red.
?- call1(colour(X)),!.
   X = red.
?- call1(colour(blue)).
   false.
?- call1('$call'(colour(X))).
   X = red
;  X = green.
?- call1(call1(colour(X))).
   X = red
;  X = green.
?- call1(atom_codes(A,[111,107])).
   A = ok.
?- twice(colour(green)).
   true.
?- twice(colour(X)).
   X = red
;  X = green.
OUT
}

@test "\$call/1 of a goal known at compile time is a direct call" {
    "$ZIPC" -d "$ROOT/test/call.pl" "$T/c.bin" > "$T/dump" 2>&1
    grep -A3 "^?- '\$call'(colour(X))\.\$" "$T/dump" | grep -q 'call(colour/1)'
    grep -A3 "^?- '\$call'('\$call'(colour(X)))\.\$" "$T/dump" | grep -q 'call(colour/1)'
}

@test "\$call/1 raises errors" {
    check() {
        printf 'colour(red).\ncall1(G) :- '"'"'$call'"'"'(G).\n?- %s.\n' "$1" > "$T/e.pl"
        run --separate-stderr "$ZIPC" -r "$T/e.pl"
        [ "$status" -eq 1 ]
        [ "${lines[1]}" = "   error($2)." ]
    }
    check "call1(G)" "instantiation_error,call/1"
    check "call1(1)" "type_error(callable,1),call/1"
    check "call1(nosuch)" "existence_error(procedure,nosuch/0),nosuch/0"
    check "call1(colour(a, b))" "existence_error(procedure,colour/2),colour/2"
    check "call1([a])" "existence_error(procedure,'.'/2),'.'/2"
}

@test "=/2 unifies its arguments" {
    run_program unify <<'OUT'
?- X=a.
   X = a.
?- a=a.
   true.
?- a=b.
   false.
?- X=Y.
   X = _L8, Y = _L8.
?- X=Y,Y=3.
   X = 3, Y = 3.
?- f(X,b)=f(a,Y).
   X = a, Y = b.
?- f(X,X)=f(a,b).
   false.
?- [H|T]=[1,2,3].
   H = 1, T = [2,3].
?- X=f(Y),Y=g(Z),Z=1.
   X = f(g(1)), Y = g(1), Z = 1.
?- f(a)=g(a).
   false.
?- f(a)=f(a,b).
   false.
?- 1=1.
   true.
?- []=[].
   true.
?- []=[a].
   false.
?- X=[1,2],X=[A|B].
   X = [1,2], A = 1, B = [2].
?- last(X,f(1)).
   X = f(1).
?- middle(X,Y,1).
   X = f(1), Y = 1.
?- p(X),X=2.
   X = 2.
?- X=1,p(X).
   X = 1.
?- X=3,p(X).
   false.
?- '$call'(X=1).
   X = 1.
?- pair(P,a,b),P=A-B.
   P = -(a,b), A = a, B = b.
?- call1(X=f(Y)),Y=2.
   X = f(2), Y = 2.
OUT
}

@test "call/1 runs conjunctions, disjunctions, if-then-else, negation and cut" {
    run_program control <<'OUT'
?- call(colour(X)).
   X = red
;  X = green
;  X = blue.
?- call((colour(X),X=green)).
   X = green
;  false.
?- call((X=1;X=2)).
   X = 1
;  X = 2.
?- call((colour(X)->Y=yes;Y=no)).
   X = red, Y = yes.
?- call((colour(nope)->Y=yes;Y=no)).
   Y = no.
?- call((colour(X)->true)).
   X = red.
?- call((colour(nope)->true)).
   false.
?- call(\+colour(nope)).
   true.
?- call(\+colour(red)).
   false.
?- call((colour(X),!)).
   X = red.
?- colour(X),call(!).
   X = red
;  X = green
;  X = blue.
?- call((colour(X),!;X=other)).
   X = red.
?- call((colour(X),(X=green->!;fail))).
   X = green.
?- call((colour(X),call(!))).
   X = red
;  X = green
;  X = blue.
?- call((colour(X),!->Y=X;Y=none)).
   X = red, Y = red.
?- call(\+ (colour(X),!,X=green)).
   X = _L8.
?- call(true).
   true.
?- call(fail).
   false.
?- call1((X=a;X=b)).
   X = a
;  X = b.
?- call1(call((X=a;X=b))).
   X = a
;  X = b.
?- call1(call1(colour(X))).
   X = red
;  X = green
;  X = blue.
?- '$call'((X=1;X=2)).
   X = 1
;  X = 2.
OUT
}

@test "call/1 raises errors" {
    check() {
        printf 'colour(red).\ncall1(G) :- call(G).\n?- %s.\n' "$1" > "$T/e.pl"
        run --separate-stderr "$ZIPC" -r "$T/e.pl"
        [ "$status" -eq 1 ]
        [ "${lines[1]}" = "   error($2)." ]
    }
    check "call1(G)" "instantiation_error,call/1"
    check "call1(1)" "type_error(callable,1),call/1"
    check "call1((colour(red), 1))" "type_error(callable,1),call/1"
    check "call1((fail ; G))" "instantiation_error,call/1"
    check "call1(nosuch)" "existence_error(procedure,nosuch/0),nosuch/0"
}

@test "catch/3 and throw/1" {
    run_program catch <<'OUT'
?- catch(throw(a),E,true).
   E = a.
?- catch(throw(f(X,Y,X)),E,true).
   X = _G3, Y = _G4, E = f(_G11,_G12,_G11).
?- catch(throw([1,2,f(A,A)]),[B,Two|T],true).
   A = _G9, B = 1, Two = 2, T = [f(_G25,_G25)].
?- catch(found,found(Y),true).
   Y = green.
?- catch(catch(throw(a),b,true),E,true).
   E = a.
?- catch(catch(throw(inner),outer,true),inner,Y=ok).
   Y = ok.
?- catch(catch(throw(a),E,throw(b(E))),F,true).
   E = _G2, F = b(a).
?- catch(colour(X),A,true).
   X = red, A = _L9
;  X = green, A = _L9
;  X = blue, A = _L9.
?- catch((colour(X),!),A,true).
   X = red, A = _L9.
?- catch((X=1;X=2),A,true).
   X = 1, A = _L9
;  X = 2, A = _L9.
?- catch(throw(a),E,(X=1;X=2)).
   E = a, X = 1
;  E = a, X = 2.
?- catch((X=a,throw(t)),t,true).
   X = _G4.
?- catch(throw(f(1)),f(X),true).
   X = 1.
?- catch((colour(X),throw(t(X))),t(Y),true).
   X = _G4, Y = red.
?- catch(q(X),b,Y=c).
   X = red, Y = _G3
;  X = green, Y = _G3
;  X = _G1, Y = c.
?- catch((catch(colour(X),A,Y=inner),throw(o)),o,Y=outer).
   X = _G8, A = _G5, Y = outer.
?- catch(colour(X),E,true),catch(throw(X),C,true).
   X = red, E = _L9, C = red
;  X = green, E = _L9, C = green
;  X = blue, E = _L9, C = blue.
?- catch(call((colour(X),throw(c(X)))),c(Y),true).
   X = _G6, Y = red.
?- call(catch(throw(a),E,true)).
   E = a.
?- catch(G,E,true).
   G = _L8, E = error(instantiation_error,call/1).
?- catch(throw(A),error(E,B),true).
   A = _G1, E = instantiation_error, B = throw/1.
?- catch(atom_codes(1,L),error(E,C),true).
   L = _G2, E = type_error(atom,1), C = atom_codes/2.
?- catch(nosuch,E,true).
   E = error(existence_error(procedure,nosuch/0),nosuch/0).
?- catch(inc(Y,X),error(E,A),true).
   Y = _G1, X = _G2, E = instantiation_error, A = _G5.
?- catch(inc(f(1),X),error(E,A),true).
   X = _G2, E = type_error(evaluable,f/1), A = _G7.
?- count(100000).
   true.
OUT
}

@test "a ball no catch/3 catches ends the query" {
    check() {
        printf 'colour(red).\n?- %s.\n' "$1" > "$T/u.pl"
        run --separate-stderr "$ZIPC" -r "$T/u.pl"
        [ "$status" -eq 1 ]
        [ "${lines[1]}" = "   $2" ]
    }
    check "throw(x)" "throw(x)."
    check "throw(f(X, [a]))" "throw(f(_G9,[a]))."
    check "catch(throw(a), b, true)" "throw(a)."
    check "catch(throw(a), E, throw(b(E)))" "throw(b(a))."
    check "catch(true, _, true), throw(x)" "throw(x)."
    check "catch(colour(X), _, true), throw(x)" "throw(x)."
    check "throw(_)" "error(instantiation_error,throw/1)."
    check "atom_codes(A, [0'n, 0'e, 0'w]), throw(A)" "throw(new)."
}

@test "backtracking takes back the atoms made since the choice point" {
    run_program atom_reset <<'OUT'
?- many(5000).
   true.
?- many(5000),keep(A).
   A = a7.
?- keep(A),many(5000),atom_codes(A,Cs).
   A = a7, Cs = [97,55].
?- catch((fresh(42,A),throw(A)),B,true).
   A = _G5, B = a42.
?- catch((fresh(43,A),throw(f(A,x))),f(B,C),true).
   A = _G5, B = a43, C = x.
?- catch((fresh(44,A),throw(A)),B,true),many(3000),atom_codes(B,Cs).
   A = _G5, B = a44, Cs = [97,52,52].
?- catch(catch((fresh(45,A),throw(A)),nomatch,true),B,true),many(3000),atom_codes(B,Cs).
   A = _G9, B = a45, Cs = [97,52,53].
?- num(0,2,I),fresh(I,A).
   I = 0, A = a0
;  I = 1, A = a1
;  I = 2, A = a2
;  false.
?- fresh(9,A),num(0,1,D),fresh(10,B),!,fresh(11,C).
   A = a9, D = 0, B = a10, C = a11.
OUT
}

@test "running out of a stack throws a resource error" {
    run_program overflow <<'OUT'
?- catch(big(100000,A),error(E,C),true).
   A = _G2, E = resource_error(global_stack), C = _G5.
?- catch(deep(100000),error(E,C),true).
   E = resource_error(local_stack), C = _G4.
?- catch(trail(5000),error(E,C),true).
   E = resource_error(trail), C = _G4.
?- catch(trail(5000),error(E,C),true),trail(100).
   E = resource_error(trail), C = _G4
;  E = resource_error(trail), C = _G4.
?- catch(big(100000,A),error(resource_error(R),B),true),big(10,L).
   A = _G2, R = global_stack, B = _G5, L = [10,9,8,7,6,5,4,3,2,1].
?- catch(catch(deep(100000),nomatch,true),error(E,A),true).
   E = resource_error(local_stack), A = _G8.
?- catch((big(7000,L),throw(L)),E,true).
   L = _G5, E = error(resource_error(global_stack),_G14).
OUT
}

@test "an uncaught resource error ends the query" {
    printf 'big(N, [N|T]) :- N > 0, !, M is N - 1, big(M, T).\nbig(_, []).\n?- big(100000, _).\n?- big(3, L).\n' > "$T/o.pl"
    run --separate-stderr "$ZIPC" -r "$T/o.pl"
    [ "$status" -eq 1 ]
    [[ "${lines[1]}" == "   error(resource_error(global_stack),_G"* ]]
    [ "${lines[3]}" = "   L = [3,2,1]." ]
}

@test "disjunction, if-then-else and negation compile to calls" {
    run_program branches <<'OUT'
?- t1(X).
   X = red.
?- t2(X).
   X = green.
?- t3(X).
   X = no.
?- t4(X).
   X = 1
;  X = 2
;  X = 3.
?- t5(X).
   X = red.
?- t6(X).
   X = red
;  X = green.
?- t7(X).
   false.
?- t7(purple).
   true.
?- t8.
   true.
?- t9(X,Y).
   X = red, Y = r
;  X = green, Y = g
;  X = blue, Y = b.
?- t10(X).
   X = red
;  X = last.
?- t11(X).
   X = red
;  X = blue
;  X = extra.
?- t12(X).
   X = red
;  X = last.
?- t13(X).
   X = red.
?- t14(L).
   L = [a]
;  L = [b]
;  false.
?- t15(X).
   X = bound.
?- t15(red).
   false.
?- t16(X).
   false.
?- t17(X,Y).
   X = 1, Y = a
;  X = 1, Y = b
;  X = 2, Y = c.
?- t18(R).
   R = green.
?- t19(X).
   X = blue.
?- t20(X).
   X = 1.
?- colour(X),X=green->Y=y;Y=n.
   X = green, Y = y.
?- (colour(X);X=q),\+X=red.
   X = green
;  X = blue
;  X = q.
?- \+colour(purple).
   true.
?- colour(X),(X=green,!;true).
   X = red
;  X = green.
OUT
}

@test "a cut in a condition, under negation or in call/1 is local to it" {
    printf 'colour(red).\ncolour(green).\nt(X) :- ( colour(X), ! -> true ; true ).\nt(last).\nu :- \\+ ( !, fail ).\nv(X) :- call(( colour(X), ! )).\nv(last).\n?- t(X).\n?- u.\n?- v(X).\n' > "$T/l.pl"
    run --separate-stderr "$ZIPC" -r "$T/l.pl"
    [ "$status" -eq 0 ]
    diff -u - <(echo "$output") <<'OUT'
?- t(X).
   X = red
;  X = last.
?- u.
   true.
?- v(X).
   X = red
;  X = last.
OUT
}

@test "type checks and the standard order of terms" {
    run_program types <<'OUT'
?- t(V),var(V).
   V = _G0
;  false.
?- t(V),nonvar(V),integer(V).
   V = 1
;  V = -3
;  false.
?- t(V),atom(V).
   V = a
;  V = []
;  V = 'hello world'
;  false.
?- t(V),atomic(V).
   V = 1
;  V = -3
;  V = a
;  V = []
;  V = 'hello world'
;  false.
?- t(V),compound(V).
   V = f(x)
;  V = [1,2]
;  V = g(_G25)
;  V = [a,b]
;  false.
?- t(V),callable(V).
   V = a
;  V = []
;  V = 'hello world'
;  V = f(x)
;  V = [1,2]
;  V = g(_G25)
;  V = [a,b]
;  false.
?- t(V),is_list(V).
   V = []
;  V = [1,2]
;  V = [a,b]
;  false.
?- t(V),ground(V).
   V = 1
;  V = -3
;  V = a
;  V = []
;  V = 'hello world'
;  V = f(x)
;  V = [1,2]
;  V = [a,b]
;  false.
?- t(V),number(V).
   V = 1
;  V = -3
;  false.
?- X=[a|X],is_list(X).
   false.
?- a==a,\+a==b,f(X)==f(X),\+f(X)==f(Y),X\==Y.
   X = _G1, Y = _L9.
?- a\=b,\+a\=a,\+f(X)\=f(1),var(X).
   X = _L8.
?- compare(O,1,a),compare(P,a,b),compare(Q,f(a),g),compare(R,X,1),compare(S,f(a,b),f(a,c)),compare(T,x,x).
   O = <, P = <, Q = >, R = <, X = _L12, S = <, T = =.
?- compare(O,[1],f(1)),compare(P,[1],[1]),compare(Q,2,10),compare(R,-1,0),compare(S,abc,abd),compare(U,zz,'Za').
   O = >, P = =, Q = <, R = <, S = <, U = >.
?- X@<1,1@<a,a@<f(A),\+b@<a,a@=<a,b@>=a,b@>a.
   X = _L8, A = _G1.
?- compare(<,1,2).
   true.
?- compare(=,1,2).
   false.
?- catch(compare(foo,1,2),E,true).
   E = error(domain_error(order,foo),compare/3).
?- catch(compare(1,1,2),E,true).
   E = error(type_error(atom,1),compare/3).
?- compare(O,f(X,Y),f(X,Z)).
   O = <, X = _G1, Y = _G2, Z = _G5.
OUT
}

@test "the library goes into an image only if the program calls it" {
    printf 'p.\n?- p.\n' > "$T/p.pl"
    printf 'p.\nc(G) :- call(G).\n?- c((p ; p)).\n' > "$T/q.pl"
    "$ZIPC" "$T/p.pl" "$T/p.bin"
    "$ZIPC" "$T/q.pl" "$T/q.bin"
    ! grep -aq call_body "$T/p.bin"
    grep -aq call_body "$T/q.bin"
    ! grep -aq catch "$T/q.bin"
    printf 'p.\n?- catch(p, _, true).\n' > "$T/c.pl"
    "$ZIPC" "$T/c.pl" "$T/c.bin"
    grep -aq catch "$T/c.bin"
}
