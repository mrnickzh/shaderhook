CXXC = g++
CXXFLAGS = -static -Wall -Wextra

app: main.o ManualMapInjection.o
	$(CXXC) main.o ManualMapInjection.o -o app

main.o: main.cpp
	$(CXXC) $(CXXFLAGS) -c main.cpp

ManualMapInjection.o: ManualMapInjection.cpp
	$(CXXC) $(CXXFLAGS) -c ManualMapInjection.cpp

clean:
	rm -f *.o app
