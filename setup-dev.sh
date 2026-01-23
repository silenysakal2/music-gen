alias build="g++ -o main main.cpp"
alias run="./main"
bnr () {
	if build; then
		run
	fi
}
