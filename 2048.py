import numpy as np
import os 
import sys
import datetime
import termios
import tty
import time
##############################################################################################################################
'''Check if there is setting.md and score.md exist or not if they do read last setting from them else use the default setting 
Game setting variables (values down below are default values)
Board Length, 
Board Width, 
Game style : 
    Slow (2), 
    Vanilla (2,4), 
    Scalled(2,4,8 --> 4,8,16 --> 8,16,32 --> ... depend on biggest block), 
    Bloody Scalled(Randome one from 2,4,8... depend on biggest block)
Special blocks :
    Remover : block with number 0 appears and if it touch any block remove that block and 
    it will be removed it self also can be pushed out of any side of matrix,
    Multiplyer : Multiply the block that it touch by 2
    Divisor : divide the block it touch by 2 
    Maxifier : looks at all the blocks on its way and turn all of them into the biggest number there was 
'''
board_row = 4
board_column = 4
board = np.full((board_row,board_column),-1)
old_board = np.full((board_row,board_column),-1)
game_mode = "Vanilla"
remover = 1
multiplier = 1 
divisor = 1
maxifier = 1
score = 0
top_score = 0
biggest_cube = 0
random_number_list = []
luck = 0
moves = 0 
spots = tuple()
##############################################################################################################################
'''Game over checks if there is any 
ligal move and 
spot to spawn a new cube 
if both are False game is over'''
def game_over():
    for row in range(board_row):
        for column in range(board_column):
            v = board[row, column]

            # empty or special → game not over
            if v == -1 or v == 0 or v == 1 or v == 3 or v == 5:
                return False

            # neighbor merge possible? (right + down only)
            if row + 1 < board_row and board[row + 1, column] == v:
                return False
            if column + 1 < board_column and board[row, column + 1] == v:
                return False
    return True
##############################################################################################################################
'''Pressing the key works no need for enter'''
def key() : 
    fd = sys.stdin.fileno()
    old = termios.tcgetattr(fd)
    try:
        tty.setraw(fd)
        ch = sys.stdin.read(1)
    finally:
        termios.tcsetattr(fd, termios.TCSADRAIN, old)
    return ch.lower()
##############################################################################################################################
'''Clearing the terminall

'''
def clear(n = 0): # Clears n last printed lines if n = 0 clear whole terminal
    if n == 0 : 
        os.system("cls" if os.name == "nt" else "clear")
        return
    for _ in range(n):
        sys.stdout.write("\033[1A")   # cursor up 1
        sys.stdout.write("\033[2K")   # erase entire line
    sys.stdout.flush()
##############################################################################################################################
'''A cube randomly appears
check for available spots in the matrix 
if no spot is available its game over 
if spots are available randomly choose a spot and spawn a random even number with a cap. 
The cap number depends on what numbers are on the screen. 
When the biggest number goes past 2048 spawns 2,4,8 past 4096 spawns 2,4,8,16 and on and on 
'''
def board_change():
    global old_board , board , board_row , board_column
    for row in range(board_row):
        for column in range(board_column):
            if old_board[row,column] != board[row,column] :
                return True
    return False 
def number_choice ():
    global old_board , board_row , board_column , board , game_mode , remover , multiplier , divisor , maxifier
    count = 0
    choices = [2,4]
    biggest_cube = np.max(board)
    while biggest_cube > 2048 :
        biggest_cube = biggest_cube / 2
        count += 1
    if count == 0 :        
        return choices
    for i in range(count) :
        choices.append(choices[-1]*2)
    return choices
#----------------------------------------------------------------------------------------------------------------------------

def cube_spawn ():
    global board_row , board_column , board , game_mode , remover , multiplier , divisor , maxifier , luck , biggest_cube
    if not np.array_equal(old_board, board) or moves == 0 :
        random_number = np.random.randint(0,100)
        random_number_list.append(int(random_number))
        luck = sum(random_number_list)/len(random_number_list)
        choices = number_choice()
        match game_mode :
            case "Slow" :
                return 2
            case "Vanilla" :
                return np.random.choice([2, 4])
            case "Scaled" :
                if remover == 1 and random_number < 7 :
                    return 0
                if divisor == 1 and 7 <= random_number < 14 :
                    return 1 
                if multiplier == 1 and 93 >= random_number > 86 :
                    return 3
                if maxifier == 1 and random_number > 93 :
                    return 5
                else:
                    if biggest_cube > 2048 :
                        return np.random.choice([choices[-1],choices[-2],choices[-3]])  
                    else :
                        return np.random.choice([choices[-1],choices[-2]])  
            case "Bloody" :
                if remover == 1 and random_number < 7 :
                    return 0
                if divisor == 1 and 7 <= random_number < 14 :
                    return 1 
                if multiplier == 1 and 93 >= random_number > 86 :
                    return 3
                if maxifier == 1 and random_number > 93 :
                    return 5
                else:
                    return np.random.choice(choices)
#----------------------------------------------------------------------------------------------------------------------------
def cube_spot ():
    global spots , board_row , board_column , board , game_mode , remover , multiplier , divisor , maxifier
    spots = tuple()
    for row in range(board_row):
        for column in range(board_column):
            if board[row,column] == -1 : 
                spots += ((row,column),)
    if len(spots) == 0 : 
        return False
    else :
        new_spot = spots[np.random.randint(0,len(spots))]
        board[new_spot] = cube_spawn()
        return True
##############################################################################################################################
''' Move functions
Fisrt check for special blocks and apply the effects 
after that starts looking from the opposite side 
(if you want the blocks to go to left it starts from the right and 
if you want them to go up it starts from bottom)
looking for the first block and move it to its new location
if there is no block at all or no block after first one moves to the next column or row
for the second block checks if it can be merged with the first one which is already moved 
for the third one the same as second one 
for the forth same as second one
'''
'''
left/right == column
[*][*][*][*]
[*][*][*][*]
[*][*][*][*]
[*][*][*][*]
up/down == row
'''
def move_right():
    global board_row, board_column, board, game_mode, remover, multiplier, divisor, maxifier

    # ---- Pass 1: apply special cubes (right to left) ----
    for row in range(board_row):
        column = board_column - 1
        while column >= 0:
            if board[row, column] != -1:
                match board[row, column]:
                    case 0:  # Remover
                        k = column
                        while k < board_column:
                            board[row, k] = -1
                            k += 1
                        column -= 1
                    case 1:  # Divisor
                        k = column
                        while k < board_column:
                            if board[row, k] == 2:
                                board[row, k] = -1
                            elif board[row, k] != -1:
                                board[row, k] = board[row, k] // 2
                            k += 1
                        board[row, column] = -1
                        column -= 1
                    case 3:  # Multiplier
                        k = column
                        while k < board_column:
                            if board[row, k] != -1:
                                board[row, k] = board[row, k] * 2
                            k += 1
                        board[row, column] = -1
                        column -= 1
                    case 5:  # Maxifier
                        k = column
                        max_number = board[board > 1].max()
                        while k < board_column:
                            if board[row, k] != -1:
                                board[row, k] = max_number
                            k += 1
                        board[row, column] = -1
                        column -= 1
                    case _:
                        column -= 1
            else:
                column -= 1

    # ---- Pass 2: slide + merge once, right to left ----
    for row in range(board_row):
        vals = []
        k = board_column - 1
        while k >= 0:
            if board[row, k] != -1:
                vals.append(board[row, k])
            k -= 1

        merged = []
        i = 0
        while i < len(vals):
            if i + 1 < len(vals) and vals[i] == vals[i + 1]:
                merged.append(vals[i] * 2)
                i += 2
            else:
                merged.append(vals[i])
                i += 1

        k = board_column - 1
        for v in merged:
            board[row, k] = v
            k -= 1
        while k >= 0:
            board[row, k] = -1
            k -= 1
def move_left():
    global board_row, board_column, board, game_mode, remover, multiplier, divisor, maxifier

    # ---- Pass 1: apply special cubes (left to right) ----
    for row in range(board_row):
        column = 0
        while column < board_column:
            if board[row, column] != -1:
                match board[row, column]:
                    case 0:  # Remover
                        k = column
                        while k >= 0:
                            board[row, k] = -1
                            k -= 1
                        column += 1
                    case 1:  # Divisor
                        k = column
                        while k >= 0:
                            if board[row, k] == 2:
                                board[row, k] = -1
                            elif board[row, k] != -1:
                                board[row, k] = board[row, k] // 2
                            k -= 1
                        board[row, column] = -1
                        column += 1
                    case 3:  # Multiplier
                        k = column
                        while k >= 0:
                            if board[row, k] != -1:
                                board[row, k] = board[row, k] * 2
                            k -= 1
                        board[row, column] = -1
                        column += 1
                    case 5:  # Maxifier
                        k = column
                        max_number = board[board > 1].max()
                        while k >= 0:
                            if board[row, k] != -1:
                                board[row, k] = max_number
                            k -= 1
                        board[row, column] = -1
                        column += 1
                    case _:
                        column += 1
            else:
                column += 1

    # ---- Pass 2: slide + merge once, left to right ----
    for row in range(board_row):
        vals = []
        k = 0
        while k < board_column:
            if board[row, k] != -1:
                vals.append(board[row, k])
            k += 1

        merged = []
        i = 0
        while i < len(vals):
            if i + 1 < len(vals) and vals[i] == vals[i + 1]:
                merged.append(vals[i] * 2)
                i += 2
            else:
                merged.append(vals[i])
                i += 1

        k = 0
        for v in merged:
            board[row, k] = v
            k += 1
        while k < board_column:
            board[row, k] = -1
            k += 1
def move_down():
    global board_row, board_column, board, game_mode, remover, multiplier, divisor, maxifier

    # ---- Pass 1: apply special cubes (bottom to top, per column) ----
    for column in range(board_column):
        row = board_row - 1
        while row >= 0:
            if board[row, column] != -1:
                match board[row, column]:
                    case 0:  # Remover
                        k = row
                        while k < board_row:
                            board[k, column] = -1
                            k += 1
                        row -= 1
                    case 1:  # Divisor
                        k = row
                        while k < board_row:
                            if board[k, column] == 2:
                                board[k, column] = -1
                            elif board[k, column] != -1:
                                board[k, column] = board[k, column] // 2
                            k += 1
                        board[row, column] = -1
                        row -= 1
                    case 3:  # Multiplier
                        k = row
                        while k < board_row:
                            if board[k, column] != -1:
                                board[k, column] = board[k, column] * 2
                            k += 1
                        board[row, column] = -1
                        row -= 1
                    case 5:  # Maxifier
                        k = row
                        max_number = board[board > 1].max()
                        while k < board_row:
                            if board[k, column] != -1:
                                board[k, column] = max_number
                            k += 1
                        board[row, column] = -1
                        row -= 1
                    case _:
                        row -= 1
            else:
                row -= 1

    # ---- Pass 2: slide + merge once, bottom to top, per column ----
    for column in range(board_column):
        vals = []
        k = board_row - 1
        while k >= 0:
            if board[k, column] != -1:
                vals.append(board[k, column])
            k -= 1

        merged = []
        i = 0
        while i < len(vals):
            if i + 1 < len(vals) and vals[i] == vals[i + 1]:
                merged.append(vals[i] * 2)
                i += 2
            else:
                merged.append(vals[i])
                i += 1

        k = board_row - 1
        for v in merged:
            board[k, column] = v
            k -= 1
        while k >= 0:
            board[k, column] = -1
            k -= 1
def move_up():
    global board_row, board_column, board, game_mode, remover, multiplier, divisor, maxifier

    # ---- Pass 1: apply special cubes (top to bottom, per column) ----
    for column in range(board_column):
        row = 0
        while row < board_row:
            if board[row, column] != -1:
                match board[row, column]:
                    case 0:  # Remover
                        k = row
                        while k >= 0:
                            board[k, column] = -1
                            k -= 1
                        row += 1
                    case 1:  # Divisor
                        k = row
                        while k >= 0:
                            if board[k, column] == 2:
                                board[k, column] = -1
                            elif board[k, column] != -1:
                                board[k, column] = board[k, column] // 2
                            k -= 1
                        board[row, column] = -1
                        row += 1
                    case 3:  # Multiplier
                        k = row
                        while k >= 0:
                            if board[k, column] != -1:
                                board[k, column] = board[k, column] * 2
                            k -= 1
                        board[row, column] = -1
                        row += 1
                    case 5:  # Maxifier
                        k = row
                        max_number = board[board > 1].max()
                        while k >= 0:
                            if board[k, column] != -1:
                                board[k, column] = max_number
                            k -= 1
                        board[row, column] = -1
                        row += 1
                    case _:
                        row += 1
            else:
                row += 1

    # ---- Pass 2: slide + merge once, top to bottom, per column ----
    for column in range(board_column):
        vals = []
        k = 0
        while k < board_row:
            if board[k, column] != -1:
                vals.append(board[k, column])
            k += 1

        merged = []
        i = 0
        while i < len(vals):
            if i + 1 < len(vals) and vals[i] == vals[i + 1]:
                merged.append(vals[i] * 2)
                i += 2
            else:
                merged.append(vals[i])
                i += 1

        k = 0
        for v in merged:
            board[k, column] = v
            k += 1
        while k < board_row:
            board[k, column] = -1
            k += 1
##############################################################################################################################
'''Settings
What numbers can be spawned vanilla : 2,4 Based on bigest block on the screen : start with 2,4 and goes up later Slow : 2 
'''
def options():
    global board_row , board_column , board , game_mode , remover , multiplier , divisor , maxifier
    while True : 
        print(f'''Type :
1 | S --> Board size
2 | G --> Game mode
Special cubes :
3 | R --> Remover 
4 | D --> Divisor
5 | E --> Multiplier
6 | X --> Maxifier
0 | Q --> Quit''')
        menu_in = key()
        match menu_in : 
            case 's' | '1' :
                board_row = int(input("Enter Rows/Y/Length of the board : "))
                board_column = int(input("Enter Column/X/Width of the board : "))
                clear()
                print(f"Board is now {board_row} Rows by {board_column} Columns Nice ;)")
            case 'g' | '2' :
                clear()
                print('''Choose Your Game Mode
1 | Z --> Slow : Only cubes with number 2 appears
2 | X --> Vanilla : Cubes with random value of 2,4 appears
3 | C --> Scaled : value of cubes are based of biggest cube on the screen and only biggest 3 choices will appear
4 | V --> Bloody Scaled : value of cubes are based of biggest cube on the screen and a random one of all of them will appear
Which is it gonna be ? ''')
                match key(): 
                    case 'z' | '1' :
                        clear()
                        game_mode = "Slow"
                    case 'x' | '2' :
                        clear()
                        game_mode = "Vanilla"
                    case 'c' | '3' :
                        clear()
                        game_mode = "Scaled"
                    case 'v' | '4' :
                        clear()
                        game_mode = "Bloody"
                    case _ :
                        clear()
                        print("Not Found")
            case 'r' | '3' :
                if remover == 0 :
                    clear()
                    remover = 1
                    print("Remover Activated")
                elif remover == 1 :
                    clear()
                    remover = 0
                    print("Remover Deactivated")
            case 'd' | '4' :
                if divisor == 0 :
                    clear()
                    divisor = 1
                    print("Divisor Activated")
                elif divisor == 1 :
                    clear()
                    divisor = 0
                    print("Divisor Deactivated")
            case 'e' | '5' :
                if multiplier == 0 :
                    clear()
                    multiplier = 1
                    print("Multiplier Activated")
                elif multiplier == 1 :
                    clear()
                    multiplier = 0
                    print("Multiplier Deactivated")
            case "x" | '6' :
                if maxifier == 0 :
                    clear()
                    maxifier = 1
                    print("Maxifier Activated")
                elif maxifier == 1 :
                    clear()
                    maxifier = 0
                    print("Maxifier Deactivated")
            case 'q' | '0' :
                clear()
                break
            case _ :
                clear()
                continue
###############################################################################################################################
'''Starting the game 
Resetting the past game variable 
    score = sum of all the blocks on the board score.sum()
    total_moves
    move_left
    move_right
    move_up
    move_down
    datetime
    spawned_remover
    spawned_multiplier
    spawned_diviser
    spawned_maxifier
    spawned_session
    spawned_global
    merged_#
    luck = average of random numers you got 
Check the settings 
    Board Size
    Game Style
    Special blocks
Start a new game session (while true loop) according to the current setting 
'''
def new_game():
    global moves , board_row , board_column , board , old_board , game_mode , remover , multiplier , divisor , maxifier , score , biggest_cube
    moves = 0
    board = np.full((board_row,board_column),-1)
    old_board = np.full((board_row,board_column),-1)
    cube_spot()
    print(f'''Welcome to {game_mode} 2048
    Hotkeys :   Quit | Q,0
                 Up|I,8
    Left|J,4    Down|K,2    Right|L,6
    ''')
    while True :
        score = board[board > 1].sum()
        biggest_cube = np.max(board)
        if moves != 0 :
            clear(board_row + 6)
        print(f'''<--{datetime.datetime.now()}-->
Biggest cube : {biggest_cube}
Luck : {luck}
Score : {score}
Moves : {moves}
{board}
''')
        move = key()
        old_board = board.copy()
        match move :
            case 'w' | 'i' | '8' :
                move_up()
            case 's' | 'k' | '2' :
                move_down()
            case 'a' | 'j' | '4' :
                move_left()
            case 'd' | 'l' | '6' :
                move_right()
            case 'q' | '0':
                return
            case _ :
                clear()
                print('Try Again')
                time.sleep(1)
        if game_over() is True :
            print('''<-------GAME OVER------->
Press a key to return to menu''')
            time.sleep(1)
            move = key()
            match move :
                case _ :
                    return
        if np.array_equal(old_board, board):
            continue
        moves += 1
        if cube_spot() == False:
            if score > top_score:
                top_score = score
            return
###############################################################################################################################
'''Main Menu 

'''
clear()
while True : 
    print(f'''<--| Welcome to Terminal 2048 |-->
----{datetime.datetime.now()}----
     Top Score : {top_score}
     Mode : {game_mode}
     Board : {board_row} by {board_column}
     Special Cubes 
     Remover : {remover} | Divisor : {divisor}
     Multiplier : {multiplier} | Maxifier : {maxifier}
     N --> New Game 
     O --> Options
     Q --> Quit''')
    menu_in = key()
    match menu_in : 
        case 'n' :
            clear()
            new_game()
        case 's':
            clear()
            continue
            #scores()
        case 'o':
            clear()
            options()
        case 'q':
            break
        case _ :
            continue