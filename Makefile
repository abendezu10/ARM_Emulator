emulator: main.cpp cpu.cpp memory.cpp bin_file.cpp
	g++ main.cpp cpu.cpp memory.cpp bin_file.cpp -o emulator 

test1: emulator
	$(MAKE) test_cases/01_case
	./emulator test_cases/01_case/test.bin

test2: emulator
	$(MAKE) test_cases/02_case
	./emulator test_cases/02_case/test.bin

test3: emulator
	$(MAKE) test_cases/03_case
	./emulator test_cases/03_case/test.bin

test4: emulator
	$(MAKE) test_cases/04_case
	./emulator test_cases/04_case/test.bin

test5: emulator
	$(MAKE) test_cases/05_case
	./emulator test_cases/05_case/test.bin


test6: emulator
	$(MAKE) test_cases/06_case
	./emulator test_cases/06_case/test.bin

test7: emulator
	$(MAKE) test_cases/07_case
	./emulator test_cases/07_case/test.bin
