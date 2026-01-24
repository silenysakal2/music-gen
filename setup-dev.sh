build () {
	g++ -o main main.cpp
}
run () {
	if ./main; then
		mpv --loop sample.wav
	fi
}
unlyrun () {
	./main
}
bnr () {
	if build; then
		run
	fi
}
