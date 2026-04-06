build () {
	g++ -o main main.cpp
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
