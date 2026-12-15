# The orderings here are the ones both sides refuse. Upstream orders two lists element by element, which this side leaves to
# Python, as it does a membership test inside a chain of comparisons; a row that renders there and refuses here pairs with
# nothing, so neither has one.
LIST_PROBES = ("[]", "[1]", "[1, 2, 3]", "[1, ]", "[[1, [2]], []]", "[1, 2.5, 'a', None, True, 10**30]",
               "[dict(a=1)]", "[dict(a=[1, 2]), []]", "[name, 1 + 1, 'a' + 'b']",
               "[1, 2, 3][0]", "[1, 2, 3][-1]", "[1, [2, 3]][1][0]", "[dict(a=1)][0]['a']",
               "1 if [] else 2", "1 if [0] else 2", "not []", "[1, 2][2]", "[1, 2]['a']",
               "1 in [1]", "2 in [1]", "1 in []", "1 in [1.0]", "2.0 in [1, 2]", "0.5 in [1]", "True in [1]",
               "0 in [False]", "2 in [True]", "10**30 in [10**30]", "'a' in ['a', 'b']", "'c' in ['a', 'b']",
               "'1' in [1]", "1 in ['1']", "'' in [None]", "None in [None]", "None in [0, False, '']",
               "[1] in [[1]]", "[1] in [[True]]", "[1] in [1]", "[] in [[]]", "[] in [None]",
               "dict(a=1) in [dict(a=1.0)]", "dict(a=1) in [dict(b=1)]", "dict(a=1) in [[1]]",
               "'c' not in ['a', 'b']", "'a' not in ['a', 'b']", "[1] not in [[2]]", "'b' in 'a b'.split()", "0 in sec_bounds",
               "[1, [2]] == [1.0, [2]]", "[] == []", "[1, 2] == [2, 1]", "[1] == [1, 1]", "['a'] == ['a']",
               "['1'] == [1]", "[None] == [None]", "[1] != [2]", "[1, 2] != [1, 2]", "'a b'.split() == ['a', 'b']",
               "dict() == dict()", "dict(a=1) == dict(a=True)", "dict(a=1, b=2) == dict(b=2, a=1)",
               "dict(a=1) == dict(b=1)", "dict(a=1) != dict(a=2)", "dict(a=[1]) == dict(a=[1])",
               "[1] == 1", "1 == [1]", "[1] == 1.0", "[True] == True", "[10**30] == 10**30", "[1] == 'a'",
               "'a' == ['a']", "[] == None", "None == []", "[] == dict()", "dict() == None", "dict(a=1) == 1",
               "dict(a=1) == 'a'", "[1] != 1", "[] != None", "[] != dict()", "dict(a=1) != 'a'",
               "sec_mesh_files == 1", "sec_mesh_files != []", "sec_bounds == [-6.28, 0, 6.28]",
               "[1] == [1] == [True]", "[1] == [1] == [2]",
               "[1] < 2", "[1] < None", "[1] < 'a'", "[1] > dict(a=1)", "dict(a=1) < dict(a=2)", "1.5 >= [1]")
