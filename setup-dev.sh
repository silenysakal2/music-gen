build () {
	g++ -o main main.cpp
}
release () {
	g++ -o main main.cpp -march=native -O3
}
run () {
	if ./main; then
		mpv --loop sample.wav
	fi
}
play () {
	mpv --loop sample.wav
}
onlyrun () {
	./main
}
bnr () {
	if build; then
		run
	fi
}
bnor () {
	if build; then
		onlyrun
	fi
}
