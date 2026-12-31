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

test8: emulator
	$(MAKE) test_cases/08_case
	./emulator test_cases/08_case/test.bin

test9: emulator
	$(MAKE) test_cases/09_case
	./emulator test_cases/09_case/test.bin

test10: emulator
	$(MAKE) test_cases/10_case
	./emulator test_cases/10_case/test.bin

test11: emulator
	$(MAKE) -C test_cases/11_case
	./emulator test_cases/11_case/test.bin

test12: emulator
	$(MAKE) -C test_cases/12_case
	./emulator test_cases/12_case/test.bin

test13: emulator
	$(MAKE) -C test_cases/13_case
	./emulator test_cases/13_case/test.bin

test14: emulator
	$(MAKE) -C test_cases/14_case
	./emulator test_cases/14_case/test.bin

test15: emulator
	$(MAKE) -C test_cases/15_case
	./emulator test_cases/15_case/test.bin

test16: emulator
	$(MAKE) -C test_cases/16_case
	./emulator test_cases/16_case/test.bin

test17: emulator
	$(MAKE) -C test_cases/17_case
	./emulator test_cases/17_case/test.bin

test18: emulator
	$(MAKE) -C test_cases/18_case
	./emulator test_cases/18_case/test.bin

test19: emulator
	$(MAKE) -C test_cases/19_case
	./emulator test_cases/19_case/test.bin

test20: emulator
	$(MAKE) -C test_cases/20_case
	./emulator test_cases/20_case/test.bin

