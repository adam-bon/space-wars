/*
 * Space Wars
 * Adam Bonarrigo - COS60006, Swinburne University, 2017
 *
 * Runs in the browser: build.sh compiles it with Emscripten against the
 * small SwinGame stand-in in lib/, which draws on the browser's canvas.
 * The high scores start empty (high_scores.dat) and the web build keeps
 * them in each player's browser.
 */

//Notes:

//player needs a shield. Boolean. IF active, immune to death. deactivates when hit. find blue aura.
//there are three boolean functions for detecting collisions between different artefacts - this could be reduced to one.


#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <stdlib.h>
#include <unistd.h>
#include <math.h>
#include <string.h>
#include "SwinGame.h"
#include "terminal_user_input.h"

#define MAX_HIGH_SCORES 10
#define SCORE_TIME_DELAY 1 //how many seconds need to pass before the score is incremented
#define SPEED 5
#define BULLET_SPEED 20
#define MAX_BULLETS 10
#define MAX_ALIENS 20 //<-MUST be divisible by 4!
#define MAX_ITEMS 2
#define MAX_ALIEN_BULLET_SPEED 3
#define MAX_BOMB_SHOTS 120 //enough for three of the biggest bombs in the air at once
#define BLAST_FRAMES 12 //how long the bomb's flash stays on screen
#define DEGREES_TO_RADIANS 0.0174532925

//How strong the bomb is. These are variables so that the test site can change them during a game (see lib/tuning.c).
int bomb_chance = 20; //out of every 100 pickups, how many are bombs
int bomb_shots = 24;  //how many shots the bomb fires, spread evenly around a circle. Each one can kill one alien
int max_bombs = 1;    //how many bombs the player can carry

#define BOSS_HEALTH 30
#define BOSS_REWARD 1000
#define MAX_BOSS_SHOTS 120
#define BOSS_SHOT_SPEED 4
#define BOSS_FRAMES 12        //the blades look the same after a sixth of a turn, so 12 pictures of them, 5 degrees apart, make a full spin
#define BOSS_FRAME_DEGREES 5
#define BOSS_WARNING_FRAMES 150
#define BOSS_DYING_FRAMES 110
#define BOSS_RAGE_FRAMES 80   //when it gets angry, it stops firing for this long, so its old shots clear before the new pattern starts
#define BOSS_ITEM_TIME 3      //pickups come faster during the fight, because the player needs the ammo
int boss_time = 120;          //how many seconds into the game the boss arrives

#define WORM_PIECES 12            //how many pieces its body starts with
#define WORM_PIECE_HEALTH 4
#define WORM_HEAD_HEALTH 12
#define WORM_HEALTH (WORM_PIECES * WORM_PIECE_HEALTH + WORM_HEAD_HEALTH)
#define WORM_REWARD 2000
#define WORM_NECK 64              //how far the first piece is behind the middle of the head
#define WORM_SPACING 44           //and how far apart the pieces are
#define TRAIL_STEP 2              //the worm remembers where its head has been, with a point every 2 pixels
#define TRAIL_POINTS 400
#define WORM_ANGLES 36            //how many pictures make a full turn
#define MAX_BLASTS 8
int worm_time = 240;              //how many seconds into the game the worm arrives. The clock stops during the first boss
int skip_first_boss = 0;          //for the test site: go straight to the first boss's reward

#define POWER_CHOICES 3
#define POWER_FLY_FRAMES 60       //how long the power-ups take to float into place
#define AMMO_DROP 5
#define RAPID_FIRE_FRAMES 10      //frames between shots: 6 a second
#define RAPID_FIRE_AMMO_DROP 18   //enough for 3 seconds
#define AUTO_SHIELD_FRAMES 1200   //20 seconds
#define BOMB_FACTORY_FRAMES 1500  //25 seconds


typedef enum alien_kind {shooter, charger, stalker} alien_kind; //type of alien

typedef enum item_kind {ammo, shield, bomb} item_kind; //the pickups/powerups

typedef struct item {

//items will drop which the aid the player

    bool active;
    bitmap bmp;
    enum item_kind kind;
    int x, y;
    int dx, dy;
    int spawn_time;
    timer item_timer;

} item_data;

typedef struct bullet {
//
// The player can fire at enemies and vice versa. each bullet has it's own properties
//
    bool active;         //has the bullet been fired?
    bitmap bmp;          //the bullet's bitmap
    int x, y;            //a location
    int dx, dy;          //an x and y movement (only a bomb's shots move sideways)
} bullet;

typedef struct bomb_data {
//
// When the player sets off a bomb, it fires a ring of shots in every direction
//
    bullet shots[MAX_BOMB_SHOTS];
    int blast_x, blast_y;   //where it went off
    int blast_frames;       //how many more frames to draw the flash for
} bomb_data;

typedef struct alien_data {
//
// Each alien ship on the screen has these values
//
    bool alive;             //is this alien alive?
    bitmap bmp;             //the bitmap
    enum alien_kind kind;   //a kind of alien
    int x, y;               //an x and y location
    int dx, dy;             //an x and y movement            
    bool leaving;           //is it flying off to make way for the boss?
    bullet alien_bullet[MAX_BULLETS]; //some aliens fire multiple bullets
    int bullet_cooldown;    //the delay between shots
    int spawn_time;         //the delay before they spawn
    timer alien_timer;     //used to trigger spawns and bullets           

} alien_data;


typedef enum power_kind {no_power, rapid_fire, auto_shield, bomb_factory} power_kind; //beating a boss gets the player one of these. They keep them until they die

typedef struct player_data {
//
// The player controls a spaceship while avoiding and shooting enemies - this is the associated data
//
    int x, y;                          //the location of the player
    int ammo;                         //how many bullets the player has left
    bitmap bmp;                         //the player's bitmap
    bullet player_bullet[MAX_BULLETS];  //players can fire an array of bullets           
    int shield;                         //how many shields are active
    int bombs;                          //how many bombs the player is carrying
    bool fire_key_held;                 //was the fire key already down last frame?
    bool bomb_key_held;                 //and the bomb key?
    bool powers[bomb_factory + 1];      //which power-ups they have
    int shield_frames;                  //how far along the next free shield is
    int bomb_frames;                    //and the next free bomb
    int fire_cooldown;                  //how many frames until rapid fire can shoot again
    bool fire_pressed;                  //has fire just been pressed? This is how a power-up gets picked
    bool alive;                         //is the player alive?

} player_data;

typedef enum boss_state {boss_waiting, boss_warning, boss_arriving, boss_fighting, boss_dying, boss_reward, boss_beaten} boss_state;

typedef struct boss_shot {
//
// The boss fires in every direction, so its shots need more exact positions than a bullet has
//
    bool active;
    float x, y;
    float dx, dy;
} boss_shot;

typedef struct power_up {
//
// One of the power-ups that float out of a boss when it's beaten
//
    enum power_kind kind;
    float x, y;     //the middle of it
} power_up;

typedef struct worm_piece {
//
// One piece of the worm's body
//
    int health;
    int hurt_frames;    //how many more frames to flash for after being hit
    float distance;     //how far behind the head it is, along the path the head took
} worm_piece;

typedef struct worm_data {
//
// The second boss: a head that weaves around the screen, and a body that follows the exact path it took
//
    float x, y;                         //the middle of the head
    float heading;                      //which way it's going, in degrees
    float target_x, target_y;           //where it wants to go
    int target_frames;                  //how many more frames until it gives up and goes somewhere else
    int moves;                          //how many places it has gone
    bool lunging;                       //is it going for the player?
    int coil_frames;                    //how many more frames it slows down for, jaws open, before it lunges
    float trail_x[TRAIL_POINTS], trail_y[TRAIL_POINTS];
    int trail_newest;
    float trail_left;                   //how far the head has gone since the newest point
    worm_piece pieces[WORM_PIECES];
    int piece_count;
    int head_health;
} worm_data;

typedef struct blast {
    float x, y;
    int frames;
} blast;

typedef enum boss_kind {eye_boss, worm_boss} boss_kind;

typedef struct boss_data {
//
// The boss that's in the game now. The first is blades that spin around an eye, firing a spiral of shots. The second is the worm.
//
    enum boss_kind kind;
    enum boss_state state;
    bitmap blades[BOSS_FRAMES];     //the blades at each angle
    int x, y;                       //the middle of the boss
    int dx;                         //an x movement
    int health;
    int frames;                     //how many frames it has been in this state for
    int hurt_frames;                //how many more frames to flash for after being hit
    int rage_frames;                //how many more frames until it fires again after getting angry
    int touch_frames;               //how many more frames until touching it can hurt the player again
    float angle;                    //how far round the blades are, in degrees
    boss_shot shots[MAX_BOSS_SHOTS];
    worm_data worm;
    blast blasts[MAX_BLASTS];
    power_up choices[POWER_CHOICES]; //its reward
    int choice_count;
    enum power_kind picked;          //the one the player took
    int hovered;                     //which of them the player is on, or -1
} boss_data;

typedef struct high_score{
//to record high scores.

    my_string name;                    //name of the player
    int score;                          //score of the player
    int name_xpos;                     //x position on screen where name will be drawn
    int score_xpos;                      //x position on screen where name will be drawn
    int ypos;                          //y position on screen where name + score will be drawn


} high_score;

typedef struct game_data {
//
// The game's overall data
//
    int score;
    int wave;                         
    player_data player;                 // There is one player
    alien_data aliens[MAX_ALIENS];      // There is an array of aliens
    item_data items;                    // Items spawn with aid the player
    bomb_data bomb;                     // The shots and flash from the last bomb to go off
    boss_data boss;                     // There is one boss
    timer game_time;                     // Keeps track over overall game time
    timer score_timer;                  //this is used to increase the players score as time passes. This one will be reset each time the score is incrememted.
    high_score high_scores[MAX_HIGH_SCORES];

} game_data;




void load_resources()
//
// Load the game's resources
//
{
    load_bitmap_named("menu", "menu@2x.png");
   
    load_bitmap_named("background", "background@2x.png");
    load_bitmap_named("player", "player.png");
    load_bitmap_named("playerbullet", "playerbullet.png");
    load_bitmap_named("alienbullet", "alienbullet.png");

    load_bitmap_named("shooter", "shooter.png");
    load_bitmap_named("charger", "charger.png");
    load_bitmap_named("stalker", "stalker.png");

    load_bitmap_named("ammo", "ammo.png");
    load_bitmap_named("small_shield", "small_shield.png");
    load_bitmap_named("shield", "shield.png");
    load_bitmap_named("bomb", "bomb.png");
    load_bitmap_named("bomb_lit", "bomb_lit.png");
    load_bitmap_named("bombshot", "bombshot.png");
    load_bitmap_named("blast", "blast.png");
    load_bitmap_named("boss", "boss@2x.png");
    load_bitmap_named("boss_eye", "boss_eye@2x.png");
    load_bitmap_named("boss_eye_angry", "boss_eye_angry@2x.png");
    load_bitmap_named("boss_eye_hit", "boss_eye_hit@2x.png");
    load_bitmap_named("boss_pupil", "boss_pupil@2x.png");
    load_bitmap_named("boss_shot", "boss_shot@2x.png");
    load_bitmap_named("worm_head", "worm_head@2x.png");
    load_bitmap_named("worm_head_open", "worm_head_open@2x.png");
    load_bitmap_named("worm_piece", "worm_piece@2x.png");
    load_bitmap_named("worm_tail", "worm_tail@2x.png");
    load_bitmap_named("worm_core", "worm_core@2x.png");
    load_bitmap_named("worm_core_hurt", "worm_core_hurt@2x.png");
    load_bitmap_named("worm_core_hit", "worm_core_hit@2x.png");
    load_bitmap_named("worm_shot", "worm_shot@2x.png");
    load_bitmap_named("power_rapid", "power_rapid@2x.png");
    load_bitmap_named("power_shield", "power_shield@2x.png");
    load_bitmap_named("power_bomb", "power_bomb@2x.png");

    load_bitmap_named("gameover", "gameover@2x.png");

    load_sound_effect_named("explosion", "explosion.wav");
    load_sound_effect_named("bullet", "bullet.wav");
    load_sound_effect_named("alien_bullet", "alien_bullet.wav");
    load_sound_effect_named("laser_recharge", "laser_recharge.wav");
    load_sound_effect_named("shield_active", "shield_active.wav");
    load_sound_effect_named("shield_impact", "shield_impact.wav");
    load_sound_effect_named("game_over", "game_over.wav");
    load_sound_effect_named("alarm", "alarm.wav");
    load_sound_effect_named("clink", "clink.wav");
}


int left_edge()
//The menus and text were laid out for a screen 800 pixels wide, but full screen can be wider. This is how far across the middle 800 pixels start.
{
    return (screen_width() - 800) / 2;
}

void draw_backdrop(const char *name)
//The backgrounds are 800 pixels wide too. Put this one in the middle, and carry on the stars either side of it.
{
    if (left_edge() > 0)
    {
        draw_bitmap_named("background", left_edge() - 800, 0);
        draw_bitmap_named("background", left_edge() + 800, 0);
    }
    draw_bitmap_named(name, left_edge(), 0);
}

bitmap alien_bitmap(alien_kind kind)
//
// Gets the bitmap for indicated alien kind
//
{
    bitmap result;

    switch (kind)
    {
        case shooter: result = bitmap_named("shooter");
                    break;
        case charger: result = bitmap_named("charger");
                    break;
        case stalker: result = bitmap_named("stalker");
                    break;

        default: result = 0;
    }
    return result;
}

bullet setup_bullet(bool is_players)
//function to initialise a bullet.
{
    bullet result;

    result.dx = 0;

    if (is_players)
    {
        result.active = false;
        result.bmp = bitmap_named("playerbullet");
        result.dy = BULLET_SPEED;
    }
    else
    {
        result.active = false;
        result.bmp = bitmap_named("alienbullet");
        result.dy = rnd_upto(10)+5;
    }


    return result;
}      

alien_kind random_alien_kind()
//assign a random alien kind
{
   alien_kind result;
   result = (alien_kind) rnd_upto(3);

    return result;
}

alien_data random_alien()
//
// Generate a random alien
//
{
    int i;

    alien_data result;

    result.alive = false;
    result.leaving = false;

    result.kind = (alien_kind) random_alien_kind();
    result.bmp = alien_bitmap(result.kind);

    result.alien_timer = create_timer();
    start_timer(result.alien_timer);

    for (i = 0; i < MAX_BULLETS; i++)
    {
        result.alien_bullet[i] = setup_bullet(false);
        result.bullet_cooldown = rnd_upto(3) + 1;
    }



    return result;

}


void setup_aliens(alien_data aliens[])
//
// Initialise all of the aliens in the game
// 
{
    int i;

    for (i = 0; i < MAX_ALIENS/4; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(20) + 5; //first wave - random spawn time between 5 and 24 seconds
    }

    for (i = i; i < MAX_ALIENS/4*2; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(35) + 25; //second wave - random spawn time between 25 and 59 seconds
    }

    for (i = i; i < MAX_ALIENS/4*3; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(60) + 60; //third wave - random spawn time between 60 and 119 seconds
    }

    for (i = i; i < MAX_ALIENS; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(30) + 120; //fourth wave random spawn time between 120 and 149 seconds
    }
}



bitmap item_bitmap(item_kind kind)
//
// Gets the bitmap for indicated item kind
//
{
    bitmap result;

    switch (kind)
    {
        case ammo: result = bitmap_named("ammo");
                    break;
        case shield: result = bitmap_named("small_shield");
                    break;
        case bomb: result = bitmap_named("bomb");
                    break;

        default: result = 0;
    }
    return result;
}

void random_item(item_data *item)
//
// Initialise the items/pickups
// 
{

        item->active = false;
        if (rnd_upto(100) < bomb_chance)
        {
            item->kind = bomb;
        }
        else
        {
            item->kind = rnd_upto(2); //random chance for a shield or ammo to spawn
        }

        item->bmp = item_bitmap(item->kind);
        item->item_timer = create_timer();
        start_timer(item->item_timer);
        item->spawn_time = 10;
        
}

void setup_player(player_data *player)
//initiliase the player record with all the required data.
{
    int i;

    player->bmp = bitmap_named("player");
    player->x = round((screen_width() - bitmap_width(player->bmp)) / 2);
    player->y = screen_height() - bitmap_height(player->bmp);
    player->ammo = 5;
    player->shield = 0;
    player->bombs = 0;
    player->fire_key_held = false;
    player->bomb_key_held = false;
    player->shield_frames = 0;
    player->bomb_frames = 0;
    for (i = no_power; i <= bomb_factory; i++)
    {
        player->powers[i] = false;
    }
    player->fire_cooldown = 0;
    player->fire_pressed = false;

    for (i = 0; i < MAX_BULLETS; i++)
    {
        player->player_bullet[i] = setup_bullet(true);
    }

}

void setup_bomb(bomb_data *bomb)
//no shots or flash until a bomb goes off
{
    int i;

    bomb->blast_frames = 0;

    for (i = 0; i < MAX_BOMB_SHOTS; i++)
    {
        bomb->shots[i] = setup_bullet(true);
        bomb->shots[i].bmp = bitmap_named("bombshot");
    }
}

void setup_boss(boss_data *boss)
//the boss waits until its time comes
{
    int i;
    static bitmap blades[BOSS_FRAMES]; //only made once, however many games get played

    boss->kind = eye_boss;
    boss->state = boss_waiting;
    boss->x = screen_width()/2;
    boss->y = -bitmap_height(bitmap_named("boss"));
    boss->dx = 2;
    boss->health = BOSS_HEALTH;
    boss->frames = 0;
    boss->hurt_frames = 0;
    boss->rage_frames = 0;
    boss->touch_frames = 0;
    boss->angle = 0;

    for (i = 0; i < BOSS_FRAMES; i++)
    {
        if (!blades[i])
        {
            blades[i] = rotate_scale_bitmap(bitmap_named("boss"), i * BOSS_FRAME_DEGREES, 1);
        }
        boss->blades[i] = blades[i];
    }

    for (i = 0; i < MAX_BOSS_SHOTS; i++)
    {
        boss->shots[i].active = false;
    }

    for (i = 0; i < MAX_BLASTS; i++)
    {
        boss->blasts[i].frames = 0;
    }
}

void setup_worm(boss_data *boss)
//turn the boss into the worm, stretched out in a line off the left of the screen
{
    int i;
    worm_data *worm = &boss->worm;

    boss->kind = worm_boss;
    boss->health = WORM_HEALTH;
    boss->hurt_frames = 0;
    boss->touch_frames = 0;

    worm->x = -70;
    worm->y = 150;
    worm->heading = 0;
    worm->target_x = 650;
    worm->target_y = 200;
    worm->target_frames = 300;
    worm->moves = 0;
    worm->lunging = false;
    worm->coil_frames = 0;
    worm->trail_newest = 0;
    worm->trail_left = 0;
    worm->piece_count = WORM_PIECES;
    worm->head_health = WORM_HEAD_HEALTH;

    for (i = 0; i < TRAIL_POINTS; i++)
    {
        //the points go backwards from the newest, wrapping around the end of the array
        worm->trail_x[(TRAIL_POINTS - i) % TRAIL_POINTS] = worm->x - i * TRAIL_STEP;
        worm->trail_y[(TRAIL_POINTS - i) % TRAIL_POINTS] = worm->y;
    }

    for (i = 0; i < WORM_PIECES; i++)
    {
        worm->pieces[i].health = WORM_PIECE_HEALTH;
        worm->pieces[i].hurt_frames = 0;
        worm->pieces[i].distance = WORM_NECK + i * WORM_SPACING;
    }
}

void setup_game(game_data *game)
//
// Initialise the game data
//
{
    game->score = 0;
    game->wave = 1;
    game->game_time = create_timer();
    game->score_timer = create_timer();
    start_timer(game->game_time);
    start_timer(game->score_timer);
    setup_aliens(game->aliens);
    random_item(&game->items);
    setup_bomb(&game->bomb);
    setup_boss(&game->boss);
    setup_player(&game->player);
   
}

bool offscreen(bitmap bmp, int x, int y)
//check if bitmap is off screen
{
    bool result = false;

    if( x < -bitmap_width(bmp)) //offscreen left
    {
        result = true;
    }
    else if(x > screen_width()) //offscreen right
    {
        result = true;
    }
    else if(y < - bitmap_height(bmp)) //offscreen top
    {
        result = true;
    }
    else if(y > screen_height()) //offscreen bottom
    {
       result = true;
    }

    return result;
}


void change_direction(bitmap bmp, int *x, int *dx)
//if the bitmap hits the edge of the screen, go the other way.

{
    if (*x < 0) //offscreen left
    {
    	*x = 1;
        *dx = -*dx;
    }

    else if (*x > (screen_width() - bitmap_width(bmp))) //offscreen right
    {
        *x = (screen_width() - bitmap_width(bmp));
        *dx = -*dx;
    }			

}

void fire_alien_bullet(bullet b[], alien_data *alien)
//handles alien bullets
{    
	int i;

	for (i = 0; i < MAX_BULLETS; i++)
    {
    	if (!b[i].active)
       	//loop through each bullet until an inactive bullet is found, then fire it by setting it to active and set it's location at the player position.
        {
            b[i].active = true;
            b[i].x = alien->x + bitmap_width(alien->bmp)/2 - 12;
            b[i].y = alien->y;
            break;
        }
    }

    play_sound_effect_named("bullet");
}

void fire_player_bullet(bullet b[], player_data *player)
//handles player bulets
{
    int i;

    if (player->ammo > 0)
    {
        for (i = 0; i < MAX_BULLETS; i++)
        {
            if (!b[i].active)
                //loop through each bullet until an inactive bullet is found, then fire it by setting it to active and set it's location at the alien ship's position.
            {
                b[i].active = true;
                player->ammo --;
                b[i].x = player->x + bitmap_width(player->bmp)/2 - 12;
                b[i].y = player->y;
                b[i].dx = 0; //the last shot in this slot might have bounced off the worm's head
                b[i].dy = BULLET_SPEED;
                break;
            
            }
        }
        play_sound_effect_named("bullet");
   }
}

void fire_bomb(bomb_data *bomb, player_data *player)
//sets off a bomb in the middle of the ship: a ring of shots, spread evenly in every direction
{
    int i;
    int fired = 0;
    int x = player->x + bitmap_width(player->bmp)/2;
    int y = player->y + bitmap_height(player->bmp)/2;
    double angle;

    if (player->bombs > 0)
    {
        player->bombs --;

        for (i = 0; i < MAX_BOMB_SHOTS && fired < bomb_shots; i++)
        {
            if (!bomb->shots[i].active)
            {
                angle = 360.0 * fired / bomb_shots * DEGREES_TO_RADIANS; //the first one goes straight up

                bomb->shots[i].active = true;
                bomb->shots[i].x = x - bitmap_width(bomb->shots[i].bmp)/2;
                bomb->shots[i].y = y - bitmap_height(bomb->shots[i].bmp)/2;
                bomb->shots[i].dx = round(sin(angle) * BULLET_SPEED);
                bomb->shots[i].dy = round(cos(angle) * BULLET_SPEED);
                fired ++;
            }
        }

        bomb->blast_x = x;
        bomb->blast_y = y;
        bomb->blast_frames = BLAST_FRAMES;

        play_sound_effect_named("explosion");
    }
}

void handle_input(player_data *player, bomb_data *bomb, bool can_shoot)
{
//if the mouse is on the screen, set the player position to the mouse, otherwise limit it to the edge of the screen. Without this, that player can
//hide half of their ship off the screen to dodge bullets    
    bool fire_key, bomb_key;

    process_events();

    if( (mouse_x() < (screen_width()- bitmap_width(player->bmp)/2) ) && (mouse_x() > (bitmap_width(player->bmp)/2)) )
    {	
    	player->x = mouse_x() - bitmap_width(player->bmp)/2;
    }
    else if( mouse_x() > screen_width() - bitmap_width(player->bmp))
	{
    	player->x = (screen_width() - bitmap_width(player->bmp)); 
    }
    else if( mouse_x() < bitmap_width(player->bmp))
    {
    	player->x = 0;
    }

    if( (mouse_y() < (screen_height() - bitmap_height(player->bmp)/2) ) && (mouse_y() > (bitmap_height(player->bmp)/2)) )
    {
    	player->y = mouse_y() - bitmap_height(player->bmp)/2;
    }
    else if( mouse_y() > screen_height() - bitmap_height(player->bmp))
    {
    	player->y = (screen_height() - bitmap_height(player->bmp)); 
    }
    else if( mouse_y() < bitmap_height(player->bmp) )
    {
    	player->y = 0;
    }
    //below is a keyboard alternative:
    //if (key_down(VK_LEFT))
    //    player->x -= SPEED;
    //if (key_down(VK_RIGHT))
    //    player->x += SPEED;
    //if (key_down(VK_UP))
    //    player->y -= SPEED;
    //if (key_down(VK_DOWN))
    //    player->y += SPEED;
    
    //left click or space fires, and right click, control or command sets off a bomb. Holding a key down only counts once.
    fire_key = key_down(VK_SPACE);
    bomb_key = key_down(VK_LCTRL) || key_down(VK_RCTRL) || key_down(VK_LMETA) || key_down(VK_RMETA);

    player->fire_pressed = mouse_clicked(LEFT_BUTTON) || (fire_key && !player->fire_key_held);

    if (player->fire_cooldown > 0)
    {
        player->fire_cooldown --;
    }

    if (!can_shoot)
    {
        //no shooting while there's a power-up to choose
    }
    else if (player->powers[rapid_fire])
    {
        //keeps firing for as long as the button or key is held
        if ((mouse_down(LEFT_BUTTON) || mouse_clicked(LEFT_BUTTON) || fire_key) && player->fire_cooldown == 0)
        {
            fire_player_bullet(player->player_bullet, player);
            player->fire_cooldown = RAPID_FIRE_FRAMES;
        }
    }
    else if (player->fire_pressed)
    {
        fire_player_bullet(player->player_bullet, player);
    }

    if (can_shoot && (mouse_clicked(RIGHT_BUTTON) || (bomb_key && !player->bomb_key_held)))
    {
        fire_bomb(bomb, player);
    }

    player->fire_key_held = fire_key;
    player->bomb_key_held = bomb_key;

    if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
    //allow toggle of full screen with ALT + ENTER
    {
        toggle_full_screen();
    }
    
}


void draw_player(player_data player)
//render the player and any active bullets
{
    int i;

    if (player.shield > 0)
    {
        draw_bitmap_named("shield", player.x - 18, player.y - 10);
    }

    draw_bitmap(player.bmp, player.x, player.y);

    for (i = 0; i < MAX_BULLETS; i++)
    {
        if (player.player_bullet[i].active)
        {
            draw_bitmap(player.player_bullet[i].bmp, player.player_bullet[i].x, player.player_bullet[i].y);
        }
    }
}

void draw_items(item_data item)
//render any items/pickups that have spawned
{
    
    if (item.active)
    {
        draw_bitmap(item.bmp, item.x, item.y);

        //a bomb's light blinks, so that it doesn't get mistaken for ammo or a shield
        if (item.kind == bomb && (timer_ticks(item.item_timer)/250) % 2 == 0)
        {
            draw_bitmap_named("bomb_lit", item.x, item.y);
        }
    }

}

void draw_bomb(bomb_data bomb)
//render the flash and the shots of a bomb that has gone off
{
    int i;
    bitmap blast = bitmap_named("blast");

    if (bomb.blast_frames > 0)
    {
        draw_bitmap(blast, bomb.blast_x - bitmap_width(blast)/2, bomb.blast_y - bitmap_height(blast)/2);
    }

    for (i = 0; i < MAX_BOMB_SHOTS; i++)
    {
        if (bomb.shots[i].active)
        {
            draw_bitmap(bomb.shots[i].bmp, bomb.shots[i].x, bomb.shots[i].y);
        }
    }
}

bool boss_is_here(const boss_data *boss)
//is the boss taking over the screen? No normal aliens while it is
{
    return boss->state != boss_waiting && boss->state != boss_beaten;
}

bool boss_is_angry(const boss_data *boss)
{
    return boss->health <= BOSS_HEALTH/2;
}

bitmap boss_blades(const boss_data *boss)
//the picture of the blades that is closest to their angle
{
    int frame = (int) floor(boss->angle / BOSS_FRAME_DEGREES) % BOSS_FRAMES;

    if (frame < 0) //the angle goes negative when it spins the other way
    {
        frame += BOSS_FRAMES;
    }

    return boss->blades[frame];
}

void draw_centred(bitmap bmp, float x, float y)
{
    draw_bitmap(bmp, x - bitmap_width(bmp)/2, y - bitmap_height(bmp)/2);
}

void draw_text_centred(const char *text, color text_color, int size, float x, float y)
//every character in this font is half as wide as the font size
{
    draw_text(text, text_color, load_font("retro.ttf", size), x - strlen(text) * size / 4.0, y);
}

bitmap power_bitmap(power_kind kind)
{
    switch (kind)
    {
        case rapid_fire: return bitmap_named("power_rapid");
        case auto_shield: return bitmap_named("power_shield");
        case bomb_factory: return bitmap_named("power_bomb");
        default: return 0;
    }
}

const char *power_name(power_kind kind)
{
    switch (kind)
    {
        case rapid_fire: return "Rapid fire";
        case auto_shield: return "Auto-shield";
        case bomb_factory: return "Bomb factory";
        default: return "";
    }
}

const char *power_effect(power_kind kind)
//what the power-up does, in a few words
{
    switch (kind)
    {
        case rapid_fire: return "Hold to keep firing";
        case auto_shield: return "Recharges in 20s";
        case bomb_factory: return "Free bomb every 25s";
        default: return "";
    }
}

int boss_reward_points(const boss_data *boss)
{
    return boss->kind == worm_boss ? WORM_REWARD : BOSS_REWARD;
}

void draw_choices(const boss_data *boss)
//render the power-ups to choose from, bobbing gently, with what they do. The one the player is on is bigger.
{
    static bitmap big[bomb_factory + 1]; //only made once
    int i;
    char points[12];

    sprintf(points, "+%d", boss_reward_points(boss));
    draw_text_centred(boss->frames < 90 ? points : "CHOOSE ONE", ColorYellow, 60, screen_width()/2, 110);
    if (boss->frames > POWER_FLY_FRAMES)
    {
        draw_text_centred("Fly onto one and press Space", ColorWhite, 20, screen_width()/2, 185);
    }

    for (i = 0; i < boss->choice_count; i++)
    {
        const power_up *choice = &boss->choices[i];
        bool hovered = i == boss->hovered;

        if (!big[choice->kind])
        {
            big[choice->kind] = rotate_scale_bitmap(power_bitmap(choice->kind), 0, 1.4);
        }
        draw_centred(hovered ? big[choice->kind] : power_bitmap(choice->kind), choice->x, choice->y + sin(boss->frames * 0.06 + i) * 4);

        if (boss->frames > POWER_FLY_FRAMES)
        {
            draw_text_centred(power_name(choice->kind), hovered ? ColorWhite : ColorYellow, 24, choice->x, choice->y + 46);
            draw_text_centred(power_effect(choice->kind), ColorWhite, 16, choice->x, choice->y + 74);
        }
    }
}

void draw_powers(const player_data *player)
//render the player's power-ups, stacked above their bombs, with the seconds until the next free shield or bomb
{
    static bitmap icons[bomb_factory + 1]; //small versions, only made once
    char seconds[12];
    int kind, frames_left;
    int y = 434;

    for (kind = rapid_fire; kind <= bomb_factory; kind++)
    {
        if (player->powers[kind])
        {
            if (!icons[kind])
            {
                icons[kind] = rotate_scale_bitmap(power_bitmap(kind), 0, 0.6);
            }
            draw_bitmap(icons[kind], 4, y);

            frames_left = 0;
            if (kind == auto_shield && player->shield_frames > 0) frames_left = AUTO_SHIELD_FRAMES - player->shield_frames;
            if (kind == bomb_factory && player->bomb_frames > 0) frames_left = BOMB_FACTORY_FRAMES - player->bomb_frames;
            if (frames_left > 0)
            {
                sprintf(seconds, "%ds", frames_left / 60 + 1);
                draw_text(seconds, ColorGrey, load_font("retro.ttf", 24), 50, y + 2);
            }

            y -= 38;
        }
    }
}

bitmap worm_bitmap(const char *name, float degrees)
//the picture of part of the worm that's turned closest to this angle. Each one is made the first time it's needed.
{
    static const char *names[] = {"worm_head", "worm_head_open", "worm_piece", "worm_tail"};
    static bitmap turned[4][WORM_ANGLES];
    int step = 360 / WORM_ANGLES;
    int frame = (int) floor(degrees / step + 0.5) % WORM_ANGLES;
    int i = 0;

    if (frame < 0)
    {
        frame += WORM_ANGLES;
    }
    while (strcmp(names[i], name) != 0)
    {
        i ++;
    }
    if (!turned[i][frame])
    {
        turned[i][frame] = rotate_scale_bitmap(bitmap_named(name), frame * step, 1);
    }

    return turned[i][frame];
}

void worm_trail(const worm_data *worm, float distance, float *x, float *y)
//where the head was this many pixels ago
{
    float steps = (distance - worm->trail_left) / TRAIL_STEP;
    int newer, older;
    float part;

    if (steps < 0)
    {
        steps = 0;
    }
    if (steps > TRAIL_POINTS - 2)
    {
        steps = TRAIL_POINTS - 2;
    }

    newer = (worm->trail_newest - (int) steps + TRAIL_POINTS) % TRAIL_POINTS;
    older = (newer - 1 + TRAIL_POINTS) % TRAIL_POINTS;
    part = steps - (int) steps;
    *x = worm->trail_x[newer] + (worm->trail_x[older] - worm->trail_x[newer]) * part;
    *y = worm->trail_y[newer] + (worm->trail_y[older] - worm->trail_y[newer]) * part;
}

bitmap worm_piece_at(const worm_data *worm, int i, float *x, float *y)
//where a piece of the body is, and its picture. The last piece is the tail.
{
    float front_x, front_y, back_x, back_y;

    worm_trail(worm, worm->pieces[i].distance, x, y);
    worm_trail(worm, worm->pieces[i].distance - 10, &front_x, &front_y);
    worm_trail(worm, worm->pieces[i].distance + 10, &back_x, &back_y);

    return worm_bitmap(i == worm->piece_count - 1 ? "worm_tail" : "worm_piece", atan2(front_y - back_y, front_x - back_x) / DEGREES_TO_RADIANS);
}

bitmap worm_head_bitmap(const worm_data *worm)
{
    return worm_bitmap(worm->lunging ? "worm_head_open" : "worm_head", worm->heading);
}

void draw_worm(const boss_data *boss)
//render the worm from the tail up, so that each piece overlaps the one behind it
{
    int i;
    float x, y;
    const char *core;
    bitmap piece;
    const worm_data *worm = &boss->worm;

    for (i = worm->piece_count - 1; i >= 0; i--)
    {
        piece = worm_piece_at(worm, i, &x, &y);
        draw_centred(piece, x, y);

        core = "worm_core";
        if (worm->pieces[i].hurt_frames > 0)
        {
            core = "worm_core_hit";
        }
        else if (worm->pieces[i].health <= WORM_PIECE_HEALTH/2)
        {
            core = "worm_core_hurt"; //nearly gone
        }
        draw_centred(bitmap_named(core), x, y);
    }

    draw_centred(worm_head_bitmap(worm), worm->x, worm->y);

    //with the body gone, a boil bursts out of the back of the head to show that it can be hurt now
    if (worm->piece_count == 0)
    {
        core = (boss->frames / 8) % 2 == 0 ? "worm_core" : "worm_core_hurt";
        draw_centred(bitmap_named(boss->hurt_frames > 0 ? "worm_core_hit" : core), worm->x - cos(worm->heading * DEGREES_TO_RADIANS) * 30, worm->y - sin(worm->heading * DEGREES_TO_RADIANS) * 30);
    }
}

void draw_eye_boss(const boss_data *boss, const player_data *player)
{
    float look_x, look_y, distance;

    draw_centred(boss_blades(boss), boss->x, boss->y);

    if (boss->hurt_frames > 0 || (boss->state == boss_dying && (boss->frames / 5) % 2 == 0))
    {
        draw_centred(bitmap_named("boss_eye_hit"), boss->x, boss->y);
    }
    else
    {
        draw_centred(bitmap_named(boss_is_angry(boss) ? "boss_eye_angry" : "boss_eye"), boss->x, boss->y);
    }

    //the eye follows the player
    look_x = player->x + bitmap_width(player->bmp)/2 - boss->x;
    look_y = player->y + bitmap_height(player->bmp)/2 - boss->y;
    distance = sqrt(look_x * look_x + look_y * look_y) + 1;
    draw_centred(bitmap_named("boss_pupil"), boss->x + look_x / distance * 17, boss->y + look_y / distance * 17);
}

void draw_boss(const boss_data *boss, const player_data *player)
//render the boss, its shots and its health
{
    int i;
    int most_health = boss->kind == worm_boss ? WORM_HEALTH : BOSS_HEALTH;
    bitmap shot = bitmap_named(boss->kind == worm_boss ? "worm_shot" : "boss_shot");

    if (boss->state == boss_warning)
    {
        if ((boss->frames / 20) % 2 == 0)
        {
            draw_text("WARNING", ColorRed, load_font("retro.ttf", 60), left_edge() + 295, 230);
        }
    }
    else if (boss->state == boss_reward)
    {
        draw_choices(boss);
    }
    else if (boss_is_here(boss))
    {
        if (boss->kind == worm_boss)
        {
            draw_worm(boss);
        }
        else
        {
            draw_eye_boss(boss, player);
        }

        if (boss->state == boss_dying)
        {
            //it goes up in a string of blasts
            for (i = 0; i < 3; i++)
            {
                draw_centred(bitmap_named("blast"), boss->x + (((boss->frames / 7 + 1) * (i * 53 + 71)) % 180) - 90, boss->y + (((boss->frames / 7 + 1) * (i * 37 + 97)) % 180) - 90);
            }
        }
        else
        {
            fill_rectangle(ColorGrey, left_edge() + 248, 8, 304, 16);
            fill_rectangle(ColorBlack, left_edge() + 250, 10, 300, 12);
            fill_rectangle(ColorRed, left_edge() + 250, 10, 300 * boss->health / most_health, 12);
        }
    }
    else if (boss->state == boss_beaten && boss->frames < 120)
    {
        draw_text_centred(power_name(boss->picked), ColorYellow, 60, screen_width()/2, 130);
    }

    for (i = 0; i < MAX_BLASTS; i++)
    {
        if (boss->blasts[i].frames > 0)
        {
            draw_centred(bitmap_named("blast"), boss->blasts[i].x, boss->blasts[i].y);
        }
    }

    for (i = 0; i < MAX_BOSS_SHOTS; i++)
    {
        if (boss->shots[i].active)
        {
            draw_centred(shot, boss->shots[i].x, boss->shots[i].y);
        }
    }
}

void draw_aliens(alien_data alien)
//render aliens that have spawned
{
	int i;
	
	if (alien.alive)
    {
    	draw_bitmap(alien.bmp, alien.x, alien.y);
    }

    for (i = 0; i < MAX_BULLETS; i++)
    {
        if (alien.alien_bullet[i].active)
        {
            draw_bitmap(alien.alien_bullet[i].bmp, alien.alien_bullet[i].x, alien.alien_bullet[i].y);
        }
    }
}

void draw_game(const game_data *game)
//the the main game, including the background, score and stats
{
    int i;

    char strscore[12];
    char strtime[12];
    char strwave[12];
    char strammo[12];
    char strshield[12];
    char strbombs[12];

    //sprintf converts integers in the game data struct to strings and stores them in the array of character variables declared above.
    //we can them use them to draw text to the GUI as per below.
    sprintf(strscore, "%d", game->score);
    sprintf(strtime, "%d", timer_ticks(game->game_time)/1000);
    sprintf(strwave, "%d", game->wave);
    sprintf(strammo, "%d", game->player.ammo);
    sprintf(strshield, "%d", game->player.shield);
    sprintf(strbombs, "%d", game->player.bombs);
    
    clear_screen_to(ColorBlack);
    draw_backdrop("background");

    draw_bomb (game->bomb);
    draw_player (game->player);
    draw_items (game->items);
    
    for (i = 0; i < MAX_ALIENS; i++)
    {    
            draw_aliens(game->aliens[i]);
    }

    draw_boss(&game->boss, &game->player);

    draw_text("Score: ",  ColorYellow, load_font("retro.ttf", 24), 0, 0);
    draw_text(strscore, ColorYellow, load_font("retro.ttf", 24), 90, 0);
    
    //draw_text("Ammo: ",  ColorYellow, load_font("retro.ttf", 24), 0, 570);
    draw_bitmap_named(game->player.bombs > 0 ? "bomb_lit" : "bomb", 5, 474); //its light is on when there's one ready to fire
    draw_powers(&game->player);
    draw_text(strbombs, ColorYellow, load_font("retro.ttf", 24), 50, 474);
    draw_bitmap_named("small_shield", 5, 512);
    draw_text(strshield, ColorYellow, load_font("retro.ttf", 24), 50, 512);
    draw_bitmap_named("ammo", 5, 550);
    draw_text(strammo, ColorYellow, load_font("retro.ttf", 24), 50, 550);

    draw_text("Timer: ",  ColorYellow, load_font("retro.ttf", 24), screen_width() - 150, 550);
    draw_text(strtime, ColorYellow, load_font("retro.ttf", 24), screen_width() - 45, 550);
    draw_text("Wave: ",  ColorYellow, load_font("retro.ttf", 24), screen_width() - 150, 570);
    draw_text(strwave, ColorYellow, load_font("retro.ttf", 24), screen_width() - 45, 570);

 
    refresh_screen();
}


void update_bullet(bullet *b, bool is_players)
//update position of a bullet
{
    if(b->active)
    {
    	if(is_players)
    	{
        	b->x += b->dx;
        	b->y -= b->dy;
        	if(b->y < 0)
        	{
            	b->active = false;
            }
        }
        else
        {
        	b->y += b->dy;
        	//printf("%d\n", b->y);
        	if(b->y > screen_height())
        	{
            	b->active = false;
            }	      
    	}
	}
}


void kill_alien(alien_data *alien)
//procedure to "kill" the alien and set up a new random alien which will spawn after some time has passed.
{

    alien->alive = false;
    reset_timer(alien->alien_timer);
    alien->spawn_time = rnd_upto(11) + 5; //dead aliens respawn between 5 and 15 seconds after being destroyed
}

void kill_player(player_data *player)
//kill the player if they are hit and have no shield up
{
    //the game waits here until the explosion sound has finished
    play_sound_effect_named("explosion");
    do
    {
        delay(1000);
    } while (sound_effect_playing(sound_effect_named("explosion") ) );

    player->alive = false;
}


void update_player(player_data *player)
//Update any active bullets in the array fired by the player
{
    int i;

    for( i = 0; i < MAX_BULLETS; i++)
    {
        update_bullet(&player->player_bullet[i], true);

        //ones that have bounced off the worm's head can leave on any side
        if (offscreen(player->player_bullet[i].bmp, player->player_bullet[i].x, player->player_bullet[i].y))
        {
            player->player_bullet[i].active = false;
        }
    }
}

void update_bomb(bomb_data *bomb)
//move the bomb's shots and count down its flash
{
    int i;

    if (bomb->blast_frames > 0)
    {
        bomb->blast_frames --;
    }

    for (i = 0; i < MAX_BOMB_SHOTS; i++)
    {
        update_bullet(&bomb->shots[i], true);

        //update_bullet only looks for shots leaving the top of the screen, but these leave on every side
        if (offscreen(bomb->shots[i].bmp, bomb->shots[i].x, bomb->shots[i].y))
        {
            bomb->shots[i].active = false;
        }
    }
}

void update_shooter(alien_data *shooter)
//update the shooter alien kind.
{
    int i;

    if(!shooter->alive)
    {
        if(timer_ticks(shooter->alien_timer)/1000 > shooter->spawn_time)
        //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            shooter->alive = true;
            shooter->dx = round(rnd() * 20 - 10); // -3 to +3 
            shooter->y = 0;
            if ((rnd_upto(2)) == 0)
            {
                shooter->x = -10;
            }
            else
            {
                shooter->x = screen_width() +10;  
            }
            reset_timer(shooter->alien_timer);
        }
    }
    else
    {  
     //if alive, update its movement, and fire bullets if the timer exceeds the bullet cooldown
       shooter->x += shooter->dx;

       change_direction(shooter->bmp, &shooter->x, &shooter->dx);
       
       if ((timer_ticks(shooter->alien_timer)/1000) > shooter->bullet_cooldown)
       {
            fire_alien_bullet(shooter->alien_bullet, shooter);
            reset_timer(shooter->alien_timer);

       }

    }

    //its bullets keep flying even after the shooter has been killed
    for( i = 0; i < MAX_BULLETS; i++)
    {
        update_bullet(&shooter->alien_bullet[i], false);
    }

}

void update_charger(alien_data *charger)
//update the charger alien kind.
{

    if(!charger->alive)
    {
        if(timer_ticks(charger->alien_timer)/1000 > charger->spawn_time)
        //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            charger->alive = true;
            charger->y = -bitmap_height(charger->bmp);
            charger->x = rnd_upto(screen_width() - bitmap_width(charger->bmp));
            charger->dy = (rnd_upto(10) + 5);
            reset_timer(charger->alien_timer);
        }
    }
    else
        //if alive, update movement, if offscreen, kill the alien so it respawns.
    {  
        charger->y += charger->dy;
        if( offscreen(charger->bmp, charger->x, charger->y) )
        {
            kill_alien(charger);
        }

    }

}

void update_stalker(alien_data *stalker, const player_data *player)
{
//update the stalker alien kind.

    if(!stalker->alive)
    {
        if(timer_ticks(stalker->alien_timer)/1000 > stalker->spawn_time)
         //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            stalker->alive = true;
            stalker->y = -bitmap_height(stalker->bmp);
            stalker->x = rnd_upto(screen_width() - bitmap_width(stalker->bmp));
            stalker->dx = rnd_upto(3) + 1;
            stalker->dy = stalker->dx;
            reset_timer(stalker->alien_timer);
        }
    }
    else
    //this enemy chases the player
    {  
        if(stalker->x < player->x)
        {
            stalker->x += stalker->dx;
        }
        else if(stalker->x > player->x)
        {
            stalker->x -= stalker->dx;
        }
        
        if(stalker->y < player->y)
        {
            stalker->y += stalker->dy;
        }
        else if (stalker->y > player->y)
        {
            stalker->y -= stalker->dy;
        }
    }

}

void update_leaving_alien(alien_data *alien)
//normal aliens fly off the top of the screen when the boss is coming. Any bullets they have already fired keep going.
{
    int i;

    if (alien->alive)
    {
        alien->y -= 12;
        if (offscreen(alien->bmp, alien->x, alien->y))
        {
            kill_alien(alien);
        }
    }

    for (i = 0; i < MAX_BULLETS; i++)
    {
        update_bullet(&alien->alien_bullet[i], false);
    }
}

void start_boss(game_data *game, boss_kind kind)
//sound the alarm, clear the screen of aliens, and stop the clocks so that the waves carry on from here after the fight
{
    int i;

    if (kind == worm_boss)
    {
        setup_worm(&game->boss);
    }

    game->boss.state = boss_warning;
    game->boss.frames = 0;
    pause_timer(game->game_time);

    for (i = 0; i < MAX_ALIENS; i++)
    {
        pause_timer(game->aliens[i].alien_timer);
        game->aliens[i].leaving = true;
    }

    play_sound_effect_named("alarm");
}

void drop_power_ups(game_data *game)
//the boss is dead: hand out the points and a shield, and let the power-ups the player doesn't have yet float out of it. Everything else waits for them to choose.
{
    int kind;
    boss_data *boss = &game->boss;

    boss->state = boss_reward;
    boss->frames = 0;
    boss->choice_count = 0;
    boss->hovered = -1;
    game->score += boss_reward_points(boss);
    game->player.shield += 1;
    play_sound_effect_named("shield_active");

    for (kind = rapid_fire; kind <= bomb_factory; kind++)
    {
        if (!game->player.powers[kind])
        {
            boss->choices[boss->choice_count].kind = (power_kind) kind;
            boss->choices[boss->choice_count].x = boss->x;
            boss->choices[boss->choice_count].y = boss->y;
            boss->choice_count ++;
        }
    }
}

bool any_power(const player_data *player)
//has the player beaten a boss?
{
    return player->powers[rapid_fire] || player->powers[auto_shield] || player->powers[bomb_factory];
}

int bomb_limit(const player_data *player)
//how many bombs the player can carry. Twice as many after the first boss, to make room for the doubled drops
{
    return any_power(player) ? max_bombs * 2 : max_bombs;
}

int ammo_drop(const player_data *player)
//how many bullets an ammo pickup is worth. Everything but shields is doubled after the first boss, and rapid fire needs even more
{
    if (player->powers[rapid_fire])
    {
        return RAPID_FIRE_AMMO_DROP;
    }
    return any_power(player) ? AMMO_DROP * 2 : AMMO_DROP;
}

void take_power_up(game_data *game, power_kind kind)
//the player keeps this one until they die, and gets some use out of it straight away. Then the normal aliens come back.
{
    int i;

    game->player.powers[kind] = true;
    game->boss.picked = kind;

    switch (kind)
    {
        case rapid_fire:
            game->player.ammo += RAPID_FIRE_AMMO_DROP;
        break;
        case auto_shield:
            game->player.shield += 1;
        break;
        case bomb_factory:
            game->player.bombs = bomb_limit(&game->player);
        break;
        default:
        break;
    }

    play_sound_effect_named("laser_recharge");
    game->boss.state = boss_beaten;
    game->boss.frames = 0;
    resume_timer(game->game_time);

    for (i = 0; i < MAX_ALIENS; i++)
    {
        resume_timer(game->aliens[i].alien_timer);
        game->aliens[i].leaving = false;
    }
}

void update_choices(game_data *game)
//move the power-ups into place, then let the player take the one they're on by pressing fire
{
    int i;
    bitmap bmp;
    power_up *choice;

    game->boss.hovered = -1;

    for (i = 0; i < game->boss.choice_count; i++)
    {
        choice = &game->boss.choices[i];
        bmp = power_bitmap(choice->kind);

        choice->x += (screen_width()/2 + (i - (game->boss.choice_count - 1) / 2.0) * 220 - choice->x) * 0.12;
        choice->y += (280 - choice->y) * 0.12;

        if (game->boss.frames > POWER_FLY_FRAMES && bitmap_collision(game->player.bmp, game->player.x, game->player.y, bmp, choice->x - bitmap_width(bmp)/2, choice->y - bitmap_height(bmp)/2))
        {
            game->boss.hovered = i;
        }
    }

    if (game->boss.hovered >= 0 && game->player.fire_pressed)
    {
        take_power_up(game, game->boss.choices[game->boss.hovered].kind);
    }
}

void update_powers(player_data *player)
//auto-shield makes a new shield when there's none left, and the bomb factory makes bombs until the player can't carry any more
{
    if (player->powers[auto_shield] && player->shield == 0)
    {
        player->shield_frames ++;
        if (player->shield_frames >= AUTO_SHIELD_FRAMES)
        {
            player->shield_frames = 0;
            player->shield = 1;
            play_sound_effect_named("shield_active");
        }
    }
    else
    {
        player->shield_frames = 0;
    }

    if (player->powers[bomb_factory] && player->bombs < bomb_limit(player))
    {
        player->bomb_frames ++;
        if (player->bomb_frames >= BOMB_FACTORY_FRAMES)
        {
            player->bomb_frames = 0;
            player->bombs += 1;
            play_sound_effect_named("laser_recharge");
        }
    }
    else
    {
        player->bomb_frames = 0;
    }
}

void fire_boss_shot(boss_data *boss, float x, float y, float degrees, float speed)
{
    int i;

    for (i = 0; i < MAX_BOSS_SHOTS; i++)
    {
        if (!boss->shots[i].active)
        {
            boss->shots[i].active = true;
            boss->shots[i].x = x;
            boss->shots[i].y = y;
            boss->shots[i].dx = cos(degrees * DEGREES_TO_RADIANS) * speed;
            boss->shots[i].dy = sin(degrees * DEGREES_TO_RADIANS) * speed;
            break;
        }
    }
}

void add_blast(boss_data *boss, float x, float y)
{
    int i;

    for (i = 0; i < MAX_BLASTS; i++)
    {
        if (boss->blasts[i].frames == 0)
        {
            boss->blasts[i].x = x;
            boss->blasts[i].y = y;
            boss->blasts[i].frames = BLAST_FRAMES;
            break;
        }
    }
}

void choose_worm_target(worm_data *worm)
//pick somewhere to go next. Every third time, and every second time once it's only a head, it goes for the player.
{
    int tries = 0;

    worm->moves ++;
    worm->lunging = worm->moves % (worm->piece_count == 0 ? 2 : 3) == 0;

    if (worm->lunging)
    {
        worm->coil_frames = 50;
        worm->target_frames = 170;
    }
    else
    {
        worm->target_frames = 240;
        do //somewhere far enough away to make a proper sweep of it
        {
            worm->target_x = 80 + rnd_upto(screen_width() - 160);
            worm->target_y = 70 + rnd_upto(270); //mostly the top half, to leave the player some room
            tries ++;
        } while (tries < 8 && hypot(worm->target_x - worm->x, worm->target_y - worm->y) < 250);
    }
}

void move_worm(boss_data *boss, const player_data *player)
//steer the head and bring the body along behind it. The shorter it gets, the faster it goes.
{
    int i;
    float want, turn, difference;
    worm_data *worm = &boss->worm;
    float speed = 2.4 + (WORM_PIECES - worm->piece_count) * 0.15;
    float most_turn = speed * 0.8;

    worm->target_frames --;
    if (worm->target_frames <= 0 || hypot(worm->target_x - worm->x, worm->target_y - worm->y) < 50)
    {
        choose_worm_target(worm);
    }

    if (worm->lunging)
    {
        if (worm->coil_frames > 0) //line up on the player. They have until it stops coiling to get out of the way
        {
            worm->coil_frames --;
            worm->target_x = player->x + bitmap_width(player->bmp)/2;
            worm->target_y = player->y + bitmap_height(player->bmp)/2;
            speed = speed * 0.5;
            most_turn = 5;
        }
        else
        {
            speed = speed * 1.45;
            most_turn = 1.5;
        }
    }

    want = atan2(worm->target_y - worm->y, worm->target_x - worm->x) / DEGREES_TO_RADIANS;
    if (!worm->lunging)
    {
        want += sin(boss->frames * 0.07) * 45; //slither
    }

    difference = fmod(want - worm->heading, 360); //turn whichever way is shorter
    if (difference > 180) difference -= 360;
    if (difference < -180) difference += 360;
    turn = difference;
    if (turn > most_turn) turn = most_turn;
    if (turn < -most_turn) turn = -most_turn;
    worm->heading = fmod(worm->heading + turn, 360);

    worm->x += cos(worm->heading * DEGREES_TO_RADIANS) * speed;
    worm->y += sin(worm->heading * DEGREES_TO_RADIANS) * speed;
    boss->x = round(worm->x);
    boss->y = round(worm->y);

    worm->trail_left += speed;
    while (worm->trail_left >= TRAIL_STEP)
    {
        worm->trail_left -= TRAIL_STEP;
        worm->trail_newest = (worm->trail_newest + 1) % TRAIL_POINTS;
        worm->trail_x[worm->trail_newest] = worm->x - cos(worm->heading * DEGREES_TO_RADIANS) * worm->trail_left;
        worm->trail_y[worm->trail_newest] = worm->y - sin(worm->heading * DEGREES_TO_RADIANS) * worm->trail_left;
    }

    for (i = 0; i < worm->piece_count; i++)
    {
        if (worm->pieces[i].hurt_frames > 0) worm->pieces[i].hurt_frames --;

        //when a piece in front has gone, close the gap
        if (worm->pieces[i].distance > WORM_NECK + i * WORM_SPACING)
        {
            worm->pieces[i].distance -= 2;
        }
    }
}

void update_worm(boss_data *boss, const player_data *player)
{
    float x, y;
    int piece;
    worm_data *worm = &boss->worm;

    move_worm(boss, player);

    if (boss->state == boss_arriving)
    {
        if (worm->x > 250)
        {
            boss->state = boss_fighting;
            boss->frames = 0;
        }
    }
    else if (boss->frames % 100 == 0 && worm->piece_count > 0)
    {
        //one of its pieces shoots at the player
        piece = rnd_upto(worm->piece_count);
        worm_trail(worm, worm->pieces[piece].distance, &x, &y);
        fire_boss_shot(boss, x, y, atan2(player->y + 44 - y, player->x + 43 - x) / DEGREES_TO_RADIANS, 3.5);
    }
}

void destroy_worm_piece(boss_data *boss, int piece)
//blow a piece out of the body. It throws off a few shots, and the ones behind it move up.
{
    int i;
    float x, y;
    int turn = rnd_upto(60);
    worm_data *worm = &boss->worm;

    worm_trail(worm, worm->pieces[piece].distance, &x, &y);
    add_blast(boss, x, y);
    play_sound_effect_named("explosion");

    for (i = 0; i < 6; i++)
    {
        fire_boss_shot(boss, x, y, turn + i * 60, 2.5);
    }

    for (i = piece; i < worm->piece_count - 1; i++)
    {
        worm->pieces[i] = worm->pieces[i + 1];
    }
    worm->piece_count --;

    if (worm->piece_count == 0)
    {
        play_sound_effect_named("alarm"); //now it's angry
    }
}

void update_boss(boss_data *boss, const player_data *player)
//move the boss and its shots. The first boss fires spirals. The gaps between the shots have to stay wide enough for the player's ship.
{
    int i;
    int arms = 2;           //how many spirals at once
    int delay_frames = 8;   //how many frames between shots
    float spin = 3;         //how many degrees it turns each frame

    if (boss_is_angry(boss)) //it turns the other way and adds another spiral
    {
        arms = 3;
        delay_frames = 10;
        spin = -2.4;
    }

    boss->frames ++;
    if (boss->hurt_frames > 0) boss->hurt_frames --;
    if (boss->rage_frames > 0) boss->rage_frames --;
    if (boss->touch_frames > 0) boss->touch_frames --;

    for (i = 0; i < MAX_BLASTS; i++)
    {
        if (boss->blasts[i].frames > 0) boss->blasts[i].frames --;
    }

    if (boss->kind == worm_boss && (boss->state == boss_arriving || boss->state == boss_fighting))
    {
        update_worm(boss, player);
    }
    else switch (boss->state)
    {
        case boss_warning:
            if (boss->frames > BOSS_WARNING_FRAMES)
            {
                boss->x = screen_width()/2;
                boss->state = boss_arriving;
                boss->frames = 0;
            }
        break;
        case boss_arriving:
            boss->angle += spin;
            boss->y += 3;
            if (boss->y >= 160)
            {
                boss->state = boss_fighting;
                boss->frames = 0;
            }
        break;
        case boss_fighting:
            boss->angle += spin;
            boss->x += boss->dx;
            boss->y = 160 + round(sin(boss->frames * 0.03) * 25);
            if (boss->x < 150)
            {
                boss->dx = 2;
            }
            else if (boss->x > screen_width() - 150)
            {
                boss->dx = -2;
            }
            if (boss->frames % delay_frames == 0 && boss->rage_frames == 0)
            {
                for (i = 0; i < arms; i++)
                {
                    float degrees = boss->angle + i * 360 / arms;

                    //from the edge of the eye
                    fire_boss_shot(boss, boss->x + cos(degrees * DEGREES_TO_RADIANS) * 50, boss->y + sin(degrees * DEGREES_TO_RADIANS) * 50, degrees, BOSS_SHOT_SPEED);
                }
            }
        break;
        case boss_dying:
            boss->angle += spin * 3;
            if (boss->frames % 25 == 1)
            {
                play_sound_effect_named("explosion");
            }
        break;
        default:
        break;
    }

    for (i = 0; i < MAX_BOSS_SHOTS; i++)
    {
        if (boss->shots[i].active)
        {
            boss->shots[i].x += boss->shots[i].dx;
            boss->shots[i].y += boss->shots[i].dy;
            if (offscreen(bitmap_named("boss_shot"), boss->shots[i].x, boss->shots[i].y))
            {
                boss->shots[i].active = false;
            }
        }
    }
}

void update_aliens(alien_data *alien, player_data *player)
//depending on what kind of alien is passed in, call the relevant procedure for that alien to update it.
{
    switch (alien->kind)
    {
        case shooter:
            update_shooter(alien);
        break;
        case charger: 
            update_charger(alien);
        break;
        case stalker:
            update_stalker(alien, player);
        break;
        default: update_shooter(alien);
    
    }


}

void spawn_boss_fight_item(item_data *item)
//during the boss fight, most pickups are ammo, and they drift across below the boss where the player can reach them
{
    if (rnd_upto(4) > 0)
    {
        item->kind = ammo;
        item->bmp = item_bitmap(ammo);
    }
    item->active = true;
    item->x = 100 + rnd_upto(screen_width() - 200);
    item->y = screen_height()/2 + 40 + rnd_upto(200);
    item->dx = item->x < screen_width()/2 ? 1 : -1;
    item->dy = 0;
    reset_timer(item->item_timer);
}

void update_items(item_data *item, bool boss_fight)
//If i decide to add more than 2 powerups, use case statement instead of if.
{

    if(!item->active)
    {
        if (boss_fight)
        {
            if (timer_ticks(item->item_timer)/1000 > BOSS_ITEM_TIME)
            {
                spawn_boss_fight_item(item);
            }
        }
        else if(timer_ticks(item->item_timer)/1000 > item->spawn_time)
        {
            item->active = true;
            item->x = rnd_upto(screen_width());
            item->y = rnd_upto(screen_height());
            if( item->x < screen_width()/2 )
            //The below determines which direction the spawned item will move. If spawned left of the centre of the screen, the item will move right and vice versa.
            //if spawned above the center of the screen, it will move down and vice versa. Otherwise items were unfairly spawning and moving off the screen which
            //was unfair for the player
            {
                item->dx = rnd_upto(4); //rand movement between 0 and 3
            }
            else
            {
                item->dx = rnd_upto(4) * -1; //rand movement between 0 and -3
            }
            if(item->y < screen_height()/2 )
            {
                item->dy = rnd_upto(4); //rand movement between 0 and 3
            }
            else
            {
                item->dy = rnd_upto(4) * -1; //rand movement between 0 and -3
            }

            reset_timer(item->item_timer);
        }
    }
    else
    {  
        item->x += item->dx;
        item->y += item->dy;
        if( offscreen(item->bmp, item->x, item->y) )
        {
            random_item(item);
        }

    }

}

bool alien_hit_player(const alien_data *alien, const player_data *player)
{
//
// Has the alien hit the player?
//
    bool result = false;
    result = bitmap_collision(alien->bmp, alien->x, alien->y, player->bmp, player->x, player->y);

    return result;
}

bool bullet_hit_alien(const alien_data *alien,  const bullet *player_bullet)
{
//
// Has a bullet hit an alien?
//
    bool result = false;

    if(player_bullet->active)
    {
    	result = bitmap_collision(alien->bmp, alien->x, alien->y, player_bullet->bmp, player_bullet->x, player_bullet->y);
    }

    return result;
}

bool bullet_hit_player(const player_data *player,  const bullet *alien_bullet)
{
//
// Has the player been hit by the alien's bullet?
//
    bool result = false;

    if(alien_bullet->active)
    {
    	result = bitmap_collision(player->bmp, player->x, player->y, alien_bullet->bmp, alien_bullet->x, alien_bullet->y);
    }

    return result;
}


void check_alien_collision(alien_data *alien, player_data *player, int *score, timer time)
//
// Check collisions between an alien, the player and bullets
//
{
    int i;

    if (alien_hit_player(alien, player) && alien->alive && !alien->leaving)
    //only kill the player if the shield isn't active, otherwise just deactivate the shield.
    {
        if(player->shield > 0)
        {
            play_sound_effect_named("shield_impact");
            player->shield --;
        }
        else
        {
            kill_player(player);
            
        }
        alien->alive = false;
    }

   
    for(i = 0; i < MAX_BULLETS; i++)
    {
        if(bullet_hit_alien(alien, &player->player_bullet[i]) && alien->alive)
        {
        	play_sound_effect_named("explosion");
            kill_alien(alien);
        	*score += 50;
        	player->player_bullet[i].active = false;

        }
        
        //only shooters fire, so only their bullets can hit the player
        if(alien->kind == shooter)
        {
            if(bullet_hit_player(player, &alien->alien_bullet[i]))
             //only kill the player if the shield isn't active, otherwise just deactivate the shield.
            {
                if(player->shield > 0)
                {
                    play_sound_effect_named("shield_impact");
                    player->shield --;
                    *score += 50;
                }
            
                else
                {   
                    kill_player(player);
           
                }
            
                alien->alien_bullet[i].active = false;
            }        
        }   
    }
}

void check_bomb_collision(alien_data *alien, bomb_data *bomb, int *score)
//
// Check collisions between an alien and the bomb's shots. Each shot is used up by the alien it hits.
//
{
    int i;

    for (i = 0; i < MAX_BOMB_SHOTS; i++)
    {
        if (alien->alive && bullet_hit_alien(alien, &bomb->shots[i]))
        {
            play_sound_effect_named("explosion");
            kill_alien(alien);
            *score += 50;
            bomb->shots[i].active = false;
        }
    }
}

void hurt_player(player_data *player)
//only kill the player if the shield isn't active, otherwise just deactivate the shield.
{
    if (player->shield > 0)
    {
        play_sound_effect_named("shield_impact");
        player->shield --;
    }
    else
    {
        kill_player(player);
    }
}

bool boss_touches(const boss_data *boss, bitmap bmp, int x, int y)
//
// Is this bitmap touching the boss's blades or eye?
//
{
    bitmap blades = boss_blades(boss);
    bitmap eye = bitmap_named("boss_eye");

    return bitmap_collision(blades, boss->x - bitmap_width(blades)/2, boss->y - bitmap_height(blades)/2, bmp, x, y)
        || bitmap_collision(eye, boss->x - bitmap_width(eye)/2, boss->y - bitmap_height(eye)/2, bmp, x, y);
}

void hit_boss(boss_data *boss, bullet shots[], int count)
//
// Each of the player's shots that has hit the boss is used up and takes one off its health
//
{
    int i;

    for (i = 0; i < count; i++)
    {
        if (shots[i].active && boss->health > 0 && boss_touches(boss, shots[i].bmp, shots[i].x, shots[i].y))
        {
            shots[i].active = false;
            boss->health --;
            boss->hurt_frames = 4;
            play_sound_effect_named("shield_impact");

            if (boss->health == BOSS_HEALTH/2) //boss_is_angry() from here on
            {
                boss->rage_frames = BOSS_RAGE_FRAMES;
                play_sound_effect_named("alarm");
            }
        }
    }
}

bool worm_touches(const worm_data *worm, bitmap bmp, int x, int y, int *piece)
//
// Is this bitmap touching the worm? If so, piece says which piece of its body, or -1 for the head
//
{
    int i;
    float piece_x, piece_y;
    bitmap picture = worm_head_bitmap(worm);

    *piece = -1;
    if (bitmap_collision(picture, round(worm->x) - bitmap_width(picture)/2, round(worm->y) - bitmap_height(picture)/2, bmp, x, y))
    {
        return true;
    }

    for (i = 0; i < worm->piece_count; i++)
    {
        picture = worm_piece_at(worm, i, &piece_x, &piece_y);
        if (bitmap_collision(picture, round(piece_x) - bitmap_width(picture)/2, round(piece_y) - bitmap_height(picture)/2, bmp, x, y))
        {
            *piece = i;
            return true;
        }
    }

    return false;
}

void hit_worm(boss_data *boss, bullet shots[], int count, bool can_bounce)
//
// Shots hurt the piece they hit. The head is armoured until the body has gone: bullets bounce off it, and a bomb's shots do nothing.
//
{
    int i, piece;
    worm_data *worm = &boss->worm;

    for (i = 0; i < count; i++)
    {
        if (shots[i].active && boss->health > 0
            && !(can_bounce && shots[i].dy < 0) //already bounced
            && worm_touches(worm, shots[i].bmp, shots[i].x, shots[i].y, &piece))
        {
            if (piece >= 0)
            {
                shots[i].active = false;
                boss->health --;
                worm->pieces[piece].health --;
                worm->pieces[piece].hurt_frames = 4;
                play_sound_effect_named("shield_impact");
                if (worm->pieces[piece].health <= 0)
                {
                    destroy_worm_piece(boss, piece);
                }
            }
            else if (worm->piece_count == 0)
            {
                shots[i].active = false;
                boss->health --;
                worm->head_health --;
                boss->hurt_frames = 4;
                play_sound_effect_named("shield_impact");
            }
            else if (can_bounce)
            {
                shots[i].dx = rnd_upto(17) - 8;
                shots[i].dy = -10;
                play_sound_effect_named("clink");
            }
            else
            {
                shots[i].active = false;
            }
        }
    }
}

void check_boss_collision(boss_data *boss, player_data *player, bomb_data *bomb)
//
// Check collisions between the boss, its shots, the player and the player's shots
//
{
    int i, piece;
    bool touching;
    bitmap shot = bitmap_named("boss_shot"); //the worm's shots are the same size and shape

    if (boss->state == boss_arriving || boss->state == boss_fighting)
    {
        if (boss->kind == worm_boss)
        {
            hit_worm(boss, player->player_bullet, MAX_BULLETS, true);
            hit_worm(boss, bomb->shots, MAX_BOMB_SHOTS, false);
            touching = worm_touches(&boss->worm, player->bmp, player->x, player->y, &piece);
        }
        else
        {
            hit_boss(boss, player->player_bullet, MAX_BULLETS);
            hit_boss(boss, bomb->shots, MAX_BOMB_SHOTS);
            touching = boss_touches(boss, player->bmp, player->x, player->y);
        }

        if (boss->health <= 0)
        {
            boss->state = boss_dying;
            boss->frames = 0;
            for (i = 0; i < MAX_BOSS_SHOTS; i++)
            {
                boss->shots[i].active = false;
            }
        }
        else if (boss->touch_frames == 0 && touching)
        {
            hurt_player(player);
            boss->touch_frames = 60; //a second to get away before it hurts again
        }
    }

    for (i = 0; i < MAX_BOSS_SHOTS; i++)
    {
        if (player->alive && boss->shots[i].active
            && bitmap_collision(player->bmp, player->x, player->y, shot, boss->shots[i].x - bitmap_width(shot)/2, boss->shots[i].y - bitmap_height(shot)/2))
        {
            boss->shots[i].active = false;
            hurt_player(player);
        }
    }
}

bool item_hit_player(const player_data *player,  const item_data *item)
{
//
// Has the player picked up an item
//
    bool result = false;

    if(item->active)
    {
        result = bitmap_collision(player->bmp, player->x, player->y, item->bmp, item->x, item->y);
    }

    return result;
}

void check_item_collision(item_data *item, player_data *player, int *score)
//
// Check collisions between an item and a player
//
{

    if (item_hit_player(player, item) && item->active)
    {
        switch (item->kind)
        {
            case ammo: 
            {
                player->ammo += ammo_drop(player);
                play_sound_effect_named("laser_recharge");
                *score += 50;
                random_item(item);

            }
            break;
            case shield: 
            {
                player->shield += 1;
                play_sound_effect_named("shield_active");
                *score += 50;
                random_item(item);
            }
            break;
            case bomb:
            {
                //with no room for another bomb, the pickup is just worth its points
                player->bombs += any_power(player) ? 2 : 1;
                if (player->bombs > bomb_limit(player))
                {
                    player->bombs = bomb_limit(player);
                }
                play_sound_effect_named("laser_recharge");
                *score += 50;
                random_item(item);
            }
            break;
        }
            
           
    }

}

void update_game(game_data *game)
//update all of the game data
{
    int i;
    int seconds = timer_ticks(game->game_time)/1000;

    update_player(&game->player);
    update_bomb(&game->bomb);

    for (i = 0; i < MAX_ALIENS; i++)
    {
        check_alien_collision(&game->aliens[i], &game->player, &game->score, game->game_time);
        check_bomb_collision(&game->aliens[i], &game->bomb, &game->score);
        if (game->aliens[i].leaving)
        {
            update_leaving_alien(&game->aliens[i]);
        }
        else
        {
            update_aliens(&game->aliens[i], &game->player);
        }
       
    }

    if (game->boss.state == boss_waiting && skip_first_boss && seconds >= 1)
    {
        start_boss(game, eye_boss);
        drop_power_ups(game);
    }
    else if (game->boss.state == boss_waiting && seconds >= boss_time)
    {
        start_boss(game, eye_boss);
    }
    else if (game->boss.state == boss_beaten && game->boss.kind == eye_boss && seconds >= worm_time)
    {
        start_boss(game, worm_boss);
    }
    update_boss(&game->boss, &game->player);
    check_boss_collision(&game->boss, &game->player, &game->bomb);
    if (game->boss.state == boss_dying && game->boss.frames > BOSS_DYING_FRAMES)
    {
        drop_power_ups(game);
    }

    if (game->boss.state == boss_reward)
    {
        update_choices(game);
        reset_timer(game->score_timer); //no points for hanging around here
    }
    update_powers(&game->player);

    //nothing new drops while the player is choosing, for the same reason
    if (game->boss.state != boss_reward || game->items.active)
    {
        update_items(&game->items, game->boss.state == boss_arriving || game->boss.state == boss_fighting);
    }
    check_item_collision(&game->items, &game->player, &game->score);

    //increase score increment each second the player survives if a new wave is reached:
    //(the score timer has to pass more than SCORE_TIME_DELAY whole seconds, so points come every 2 seconds)
  

    if( timer_ticks(game->game_time)/1000 >= 120 && !(boss_is_here(&game->boss) && game->boss.kind == eye_boss))
    {
        game->wave = 4;
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += 20;
            reset_timer(game->score_timer);
        }
    }
    else if( timer_ticks(game->game_time)/1000 >= 60)
    {
        game->wave = 3;
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += 15;
            reset_timer(game->score_timer);
        }
    }
    else if( timer_ticks(game->game_time)/1000 >= 25)
    {
        game->wave = 2;
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += 10;
            reset_timer(game->score_timer);
        }
    }
    else
    {    
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += 5;
            reset_timer(game->score_timer);
        }
    }
    

}

void populate_file_scores(FILE *file_ptr, high_score a_score)
//writes a single score record to the file

{

    fprintf(file_ptr, "%s\n", a_score.name.str);
    fprintf(file_ptr, "%d\n", a_score.score);
}

void write_scores_to_file(high_score high_scores[])
//does exactly that!
{

    FILE *file_ptr;
    int i;

    if ((file_ptr = fopen("high_scores.dat", "w")) == NULL)
    printf("File could not be opened");
    else

    for (i = 0; i < MAX_HIGH_SCORES; i++)
    {
        populate_file_scores(file_ptr, high_scores[i]);
    }

    fclose(file_ptr);

}

void update_high_scores(my_string name, int player_score, high_score high_scores[], int position)
//move all existing scores down one spot from the position where the player's score will be inserted,
//then insert the players score into the table.
{
    int i;

    for(i = MAX_HIGH_SCORES -1; i > position; i--)
    {
        strncpy(high_scores[i].name.str, high_scores[i-1].name.str, 256);    
        high_scores[i].score = high_scores[i-1].score;
    
    }
    
    strncpy(high_scores[position].name.str, name.str, 256); //cannot assign directly to arrays of strings - need to use strncpy instead
    high_scores[position].score = player_score;

    write_scores_to_file(high_scores);
}

void game_over(int player_score, high_score high_scores[])
{
    //check if player score is higher than any existing scores in the table. If so, update the table of high scores. Logic set out so that scores will always be in descending order.
    int i, position;
    bool new_high_score = false;
    my_string name;
 
    show_mouse();

    play_sound_effect_named("game_over");


    for(i = 0; i < MAX_HIGH_SCORES; i++)
    {
        if(player_score > high_scores[i].score && !new_high_score) 
        {
            new_high_score = true;
            position = i;
        }
    }
    
    do
    {
       if(new_high_score)
        {
            clear_screen_to(ColorBlack);
            draw_backdrop("gameover");
        
            
            draw_text("New high score!", ColorYellow, load_font("retro.ttf", 24), left_edge() + 310, 340);
            
            draw_text("Enter your name: ", ColorYellow, load_font("retro.ttf", 24), left_edge() + 250, 430);
            if(!reading_text() && !key_down(VK_RETURN))
            {
                start_reading_text(ColorYellow, 25, load_font("retro.ttf", 24), left_edge() + 470, 430);
              
            }
            text_read_as_ascii(name.str);
            if( key_down(VK_RETURN) )
            {
                new_high_score = false;
                update_high_scores(name, player_score, high_scores, position);
            }

            
            process_events();
            refresh_screen();
        }
        else
        {
            clear_screen_to(ColorBlack);
            draw_backdrop("gameover");
            draw_text("Press Esc to return to the main menu.", ColorYellow, load_font("retro.ttf", 24), left_edge() + 175, 400);
            process_events();
            refresh_screen();
        }
     
        if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
        //allow toggle of full screen with ALT + ENTER
        {
            toggle_full_screen();
        }

    }

    while ( ! window_close_requested() && ! key_down(VK_ESCAPE) );

}

void new_game(game_data *main_game_data)
{
   setup_game(main_game_data);
   hide_mouse(); 
   main_game_data->player.alive = true;

   do
   //main game loop
    {
        if(main_game_data->player.alive)
        {
            handle_input(&main_game_data->player, &main_game_data->bomb, main_game_data->boss.state != boss_reward);
            update_game(main_game_data);
            draw_game(main_game_data);
            refresh_screen_restrict_fps(60);
        }
        else
        {
            game_over(main_game_data->score, main_game_data->high_scores);
        }

    } while ( ! window_close_requested() && ! key_down(VK_ESCAPE) );

   
}


void populate_score(FILE *file_ptr, high_score *a_score, int ypos)
//poplulate a single score record in the array

{   
    fscanf(file_ptr, " %255[^\n]%*c", a_score->name.str);
    fscanf(file_ptr, "%d", &a_score->score);
    a_score->name_xpos = 260;
    a_score->score_xpos = 500;
    a_score->ypos = ypos;
}

void read_scores_from_file(high_score scores[])
//reads in the list of high scores from the data file
{

    int i;
    FILE *file_ptr;

    int score_ypos = 120;

    if ((file_ptr = fopen("high_scores.dat", "r")) == NULL)
        printf("File could not be opened\n");
    else 
    {
        for (i = 0; i < MAX_HIGH_SCORES; i++)
        {
            populate_score(file_ptr, &scores[i], score_ypos);
            score_ypos += 40;
        }
    }

fclose(file_ptr);
}

void draw_score(high_score score)
{
    char strscore[50];

    draw_text(score.name.str, ColorYellow, load_font("retro.ttf", 24), left_edge() + score.name_xpos, score.ypos);
    sprintf(strscore, "%d", score.score);
    draw_text(strscore, ColorYellow, load_font("retro.ttf", 24), left_edge() + score.score_xpos, score.ypos);

}

bool menu_button_clicked(int x1, int x2, int y1, int y2)
//returns true if the mouse button is clicked while the cursor is within the region range passed in.
//I have made this function into a library for use in future programs!
{
    bool result = false;
    
    if( mouse_clicked(LEFT_BUTTON) )
    {
        if ( (mouse_x() >= x1) && (mouse_x() <= x2) )  
        {
            if( (mouse_y() >= y1) && (mouse_y() <= y2) )
            {
                result = true;
            }
        }
    }
    
    return result;
}

void display_high_scores(high_score scores[])
{
//procedure to draw the table of high scores.

    int i;

    do
    {
        process_events();
        clear_screen_to(ColorBlack);
        draw_backdrop("background");
        show_mouse();

        draw_text("HIGH SCORES", ColorYellow, load_font("retro.ttf", 60), left_edge() + 235, 10);

        for(i = 0; i < MAX_HIGH_SCORES; i++)
        {
            draw_score(scores[i]);

            draw_text("HIGH SCORES", ColorYellow, load_font("retro.ttf", 60), left_edge() + 235, 10);

        }
        
        draw_text("Press Esc to return to the main menu.", ColorWhite, load_font("retro.ttf", 20), left_edge() + 220, 550); //this should be moved to calling procedure

    refresh_screen();

        if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
        //allow toggle of full screen with ALT + ENTER
        {
            toggle_full_screen();
        }

    } while ( ! window_close_requested() && ! key_down(VK_ESCAPE));       
}


int main()
{
    game_data main_game_data;
    bool newgame_clicked, highscore_clicked, quit_clicked = false;
    bool escape_held = false; //was escape already down? The press that ends a game is still down when the menu appears

    //open_audio();
    open_graphics_window("Space Wars", 800, 600);
    //toggle_full_screen();

    load_default_colors();
    load_resources();

    read_scores_from_file(main_game_data.high_scores);
        
//main menu - loop displaying this screen until one of the menu items are selected
   do
   {
        process_events();
        clear_screen_to(ColorBlack);
        draw_backdrop("menu");
        draw_text("Toggle full screen (recommended): ALT + ENTER", ColorGrey, load_font("retro.ttf", 20), left_edge() + 180, 550);
        refresh_screen();
        show_mouse();

        newgame_clicked = menu_button_clicked(left_edge() + 292, left_edge() + 488, 340, 370); //coordinates easily obtained by opening menu bmp in mspaint
        highscore_clicked = menu_button_clicked(left_edge() + 267, left_edge() + 538, 386, 415);
        quit_clicked = menu_button_clicked(left_edge() + 343, left_edge() + 438, 429, 460);

        //escape goes back one step at a time: from the game to the menu, then from full screen to a window
        if(key_down(VK_ESCAPE) && !escape_held)
        {
            leave_full_screen();
        }

        if(newgame_clicked)
        {
            new_game(&main_game_data);
        }

        if(highscore_clicked)
        {
            display_high_scores(main_game_data.high_scores);
        }

        escape_held = key_down(VK_ESCAPE);
        
        if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
        {
            toggle_full_screen();
        }
    
    }   while( !quit_clicked && !window_close_requested() );
    
    return 0;
}
