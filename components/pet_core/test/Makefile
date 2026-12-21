CXXFLAGS = -std=c++17 -Wall -Wextra -O1 -g -I../include
test: test_pet_core.cc ../pet_core.cc ../include/pet_core.h ../include/game_data_gen.h
	g++ $(CXXFLAGS) test_pet_core.cc ../pet_core.cc -o test_pet_core -lm && ./test_pet_core
