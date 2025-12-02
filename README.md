# Readme 

This is the readme for a C app with minimal UI i want it to be like some tsoding app where even though the UI is the focus and totally needed it is minimal, akin to a lot of suckless software (dwm dwmblocks dunst dmmenu etc)

The idea is super simple:

It is to have the Eisenhower matrix be represented in 4 squares one each color 
liike red, lighter yellow, green and brown 

the first row has two columns, first column is urgent and important, second column is not urgent but important
The second row has the not important but urgent and not urgent & not important

Inside the square of "urgent and important" it should say "do it" 
Inside the square of "urgent not imnportant" it should say "delegate it"
Inside the square of "not important but urgent" it should say "schedule it"
Inside the square of "not important and not urgent" it should say "delete it"   

THATS THE FIRST PART!

It should be able to, with bash scripts like dmenu for example, be able to WITHIN A GIIVEN DDIRECTORY SPECIFIED IN MY CUSTOM BASH SCRIPT see notes in a diirectory, those notes should be able to be "dropped" into the 4 squares of the eisenhower matrix by starting to write their name in the square and then pressing enter wiith fzf to find it faster, the notes shouldnt be seen in the square unless i cliick on each square whiich then should just zoom in aka just render the whole color square only wiith the tasks names and a plus button to add more tasks/notes to the square 

THATS THE SECOND PART!

The idea is to "emulate" or moreso try to do this to fit in the context of suckless style of open source software.
----------------------
Installation Guide:
```bash
#1 clone repo
git clone https://github.com/jcl/EisenShower.git 
#2 cd into it
cd EisenShower
#3 make & make install
- make && sudo make install
#4 create symlink or just do whatev you want to use it like a bash alias
- sudo ln -s /usr/local/bin/eisenshower /usr/local/bin/em
```

