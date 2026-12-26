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
#include "coop.h"

#define MAX_HIGH_SCORES 10
#define SCORE_TIME_DELAY 1 //how many seconds need to pass before the score is incremented
#define SPEED 5
#define AMMO_AT_START 5
#define BULLET_SPEED 20
#define MAX_BULLETS 10
#define WAVE_ALIENS 5       //how many aliens join in each of the first four waves
#define COOP_WAVE_ALIENS 6  //and when there are two players
#define EXTRA_ALIENS 10     //the rest join in one at a time, every second wave from wave 5
#define MAX_ALIENS (COOP_WAVE_ALIENS * 4 + EXTRA_ALIENS)
#define NEVER 1000000000
#define MAX_ALIEN_BULLET_SPEED 3
#define MAX_BOMB_SHOTS 400 //enough to set off a stack of bombs in a hurry
#define BLAST_FRAMES 12 //how long the bomb's flash stays on screen
#define DEGREES_TO_RADIANS 0.0174532925

#define ENDLESS_TIME 300      //wave 5 starts after this many seconds, and then there's a new wave every WAVE_TIME seconds until the player dies
#define WAVE_TIME 60
#define WAVE_SPEED_UP 0.03     //how much faster the aliens get with each wave from wave 5
#define WAVE_RESPAWN_UP 0.05   //and how much sooner they come back
#define LONGEST_RESPAWN 15

//The enemies turn up one kind at a time, this many seconds into the game. Chargers are there from the start
#define SHOOTER_TIME 25
#define STALKER_TIME 60
#define THIEF_TIME 120        //after the first boss
#define SPLITTER_TIME 180
#define THIEF_SPEED 5
#define THIEF_WAIT 500        //milliseconds it gives the player to get to a pickup before it goes for it
#define THIEF_GAP 420         //frames between one thief coming and the next
#define ITEM_GAP 10           //seconds between pickups...
#define THIEF_ITEM_GAP 7      //...and once there are thieves around to steal them

//Two players
#define PLAYERS 2
#define COOP_HEALTH 1.4       //how much tougher the bosses are
#define COOP_ITEM_GAP 6       //each player gets a pickup of their own this often...
#define COOP_THIEF_ITEM_GAP 4  //...and this often once there are thieves
#define REVIVED_SHIELDS 1     //what a player gets when they're brought back
#define MESSAGE_FRAMES 240    //how long it says that a mate's down
#define COOP_HATCHED 3        //how many more of the queen's aliens can be out at once
#define SAFE_FRAMES 180       //nothing can hurt a ship for this long after it starts or gets brought back
#define CRASH_FRAMES 90       //how long the players have to get apart before they can hurt each other again
#define FRIENDLY_FRAMES 30    //so that a mate's bomb only counts once
#define REVIVE_CHANCE 35      //while a player's down, how many out of every 100 pickups are revives
#define WRECK_SPEED 2.4
#define WRECK_ANGLES 24
#define CHOICE_FRAMES 1200    //once one player has chosen a power-up, how long the other has
#define HISTORY 40            //how many frames the host remembers. See seen_by()

#define THIRD_THIEF_WAVE 6    //there are up to two at once before this wave, and three from then on
#define MAX_SPLINTERS 45
#define SPLINTER_ANGLES 24    //how many pictures make a full turn
#define SPLINTER_TURN 26      //how many frames the pieces drift apart for, turning to face the player, before they go
#define SPLINTER_SPEED 7
#define LAST_WAVE_TIME 30     //once the last boss has been, a new wave comes this often instead
#define FIGHT_GAP 120         //after the first two, there's another boss fight every 2 minutes

//For the test site: start part of the way through a game (see lib/tuning.c)
int start_seconds = 0;
int start_fight = 0;          //how many boss fights have already happened
int start_powers = 0;         //which power-ups the player has: 1 for rapid fire, 2 for auto-shield and 4 for the bomb factory, added together
int start_shields = 0;
int start_bombs = 0;
int start_ammo = AMMO_AT_START;

//How strong the bomb is. These are variables so that the test site can change them during a game (see lib/tuning.c).
int bomb_chance = 20; //out of every 100 pickups, how many are bombs
int bomb_shots = 24;  //how many shots the bomb fires, spread evenly around a circle. Each one can kill one alien

#define BOSS_HEALTH 30
#define BOSS_REWARD 1000      //for the first fight. Each one after that is worth another 1000
#define MAX_BOSS_SHOTS 200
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
#define WORM_NECK 64              //how far the first piece is behind the middle of the head
#define WORM_SPACING 44           //and how far apart the pieces are
#define TRAIL_STEP 2              //the worm remembers where its head has been, with a point every 2 pixels
#define TRAIL_POINTS 400
#define WORM_ANGLES 36            //how many pictures make a full turn
#define MAX_BLASTS 24

#define QUEEN_REWARD 20000
#define QUEEN_SACS 4              //egg sacs, which hatch into aliens
#define QUEEN_GUNS 4
#define QUEEN_HEART (QUEEN_SACS + QUEEN_GUNS)
#define QUEEN_PARTS (QUEEN_HEART + 1)
#define SAC_HEALTH 8
#define GUN_HEALTH 8
#define HEART_HEALTH 42
#define HEART_ATTACK 170          //how many frames each of her last attacks goes for
#define HEART_REST 90             //and how long she stops for after it. That's the time to shoot. It's shorter once she's half dead
#define HEART_SHORT_REST 55
#define QUEEN_Y 135               //where she stops
#define QUEEN_DYING_FRAMES 300
#define HATCH_FRAMES 45           //how long a sac swells up for before it hatches
#define MOST_HATCHED 5            //how many of them can be out at once
#define VICTORY_FRAMES 330
int worm_time = 240;              //how many seconds into the game the worm arrives. The clock stops during the first boss
int skip_first_boss = 0;          //for the test site: go straight to the first boss's reward

#define POWER_CHOICES 3
#define POWER_FLY_FRAMES 60       //how long the power-ups take to float into place
#define AMMO_DROP 5
#define RAPID_FIRE_FRAMES 10      //frames between shots: 6 a second
#define RAPID_FIRE_AMMO_DROP 18   //enough for 3 seconds
#define AUTO_SHIELD_FRAMES 1200   //20 seconds
#define BOMB_FACTORY_FRAMES 1500  //25 seconds


typedef enum alien_kind {shooter, charger, stalker, thief, splitter} alien_kind; //type of alien. The thief steals pickups, and the splitter breaks into three when it's shot

typedef enum item_kind {ammo, shield, bomb, revive} item_kind; //the pickups/powerups. A revive only turns up while one of two players is down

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
    bool seen;              //has it turned up yet?
    int frames;             //how long it has been on the screen for (only thieves and splitters use this)
    bool carrying;          //has this thief stolen something?
    enum item_kind loot;    //and what was it?
    int target_x, target_y; //where a thief is wandering to

} alien_data;


typedef struct splinter {
//
// One of the three little ships that a splitter breaks into
//
    bool active;
    float x, y;     //the middle of it
    float dx, dy;
    float heading;  //which way it's pointing, in degrees
    int turn_frames; //how many more frames until it stops turning and goes
} splinter;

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
    bool powers[bomb_factory + 1];      //which power-ups they have
    int shield_frames;                  //how far along the next free shield is
    int bomb_frames;                    //and the next free bomb
    int fire_cooldown;                  //how many frames until rapid fire can shoot again
    bool fire_pressed;                  //has fire just been pressed? This is how a power-up gets picked
    bool fire_blocked;                  //after picking one, fire has to be let go of before it shoots again
    bool alive;                         //is the player alive?

    //these are for two players
    int number;                         //0 for the host, and 1 for the player who joined
    bool here;                          //are they still connected?
    int seen_frame;                     //the last frame they had seen when they moved here
    int safe_frames;                    //how many more frames nothing can hurt them for
    int friendly_frames;                //and how many more their mate's shots can't
    bool has_revive;                    //are they carrying one?
    float wreck_x, wreck_y;             //the middle of what's left of their ship, once they're dead
    float wreck_dx, wreck_dy;
    float wreck_angle;
    int down_frames;                    //how long they've been dead for

} player_data;

typedef enum boss_state {boss_waiting, boss_warning, boss_arriving, boss_fighting, boss_dying, boss_gone, boss_reward, boss_beaten} boss_state; //gone means it's dead, but the fight isn't over if the other boss is still there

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
    int piece_health;                   //how much each piece starts with
    int head_health;
} worm_data;

typedef struct blast {
    float x, y;
    int frames;
} blast;

//where the middle of each of the queen's parts is, from the middle of her body (art/make_queen.py has the sockets in the same places),
//and how close a shot has to get
const int QUEEN_PART_X[QUEEN_PARTS] = {-292, -160, 160, 292, -226, -92, 92, 226, 0};
const int QUEEN_PART_Y[QUEEN_PARTS] = {56, 84, 84, 56, 66, 90, 90, 66, 66};
const int QUEEN_PART_SIZE[QUEEN_PARTS] = {32, 32, 32, 32, 24, 24, 24, 24, 38};

typedef enum queen_stage {queen_sacs, queen_guns, queen_heart} queen_stage; //what has to be destroyed next

typedef struct queen_data {
//
// The mother of all the aliens. Her sacs hatch aliens until they're all gone, then her guns open up, and then so do her ribs
//
    enum queen_stage stage;
    int stage_frames;                   //how long it has been this stage for
    int health[QUEEN_PARTS];
    int heart_health;                   //how much her heart starts with
    int hurt_frames[QUEEN_PARTS];       //how many more frames each of them flashes for after being hit
    int hatching;                       //which sac is swelling up, or -1
    int hatch_frames;                   //and for how long. When there isn't one, it's how long until the next
    float x;                            //boss_data only has whole pixels, and she moves slowly
    float ribs;                         //how far each side has opened
} queen_data;

typedef enum boss_kind {eye_boss, worm_boss, queen_boss} boss_kind;

typedef enum boss_fight {eye_fight, worm_fight, both_fight, queen_fight, fight_count} boss_fight; //the order they come in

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
    int most_health;
    int reward;                     //how many points it's worth
    int frames;                     //how many frames it has been in this state for
    int hurt_frames;                //how many more frames to flash for after being hit
    int rage_frames;                //how many more frames until it fires again after getting angry
    int touch_frames[PLAYERS];      //how many more frames until touching it can hurt each player again
    float angle;                    //how far round the blades are, in degrees
    boss_shot shots[MAX_BOSS_SHOTS];
    worm_data worm;
    queen_data queen;
    blast blasts[MAX_BLASTS];
    power_up choices[PLAYERS][POWER_CHOICES]; //its reward. Each player gets their own to choose from
    int choice_count[PLAYERS];
    enum power_kind picked[PLAYERS];  //the one they took
    int hovered[PLAYERS];             //which of them they're on, or -1
    bool chosen[PLAYERS];             //have they finished choosing?
    int choice_frames;                //how long the last player has been choosing for
} boss_data;

typedef struct high_score{
//to record high scores.

    my_string name;                    //name of the player
    int score;                          //score of the player
    bool crowned;                       //did they kill the queen?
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
    player_data players[PLAYERS];
    int player_count;                   // How many of them are playing
    int frame;                          // How many frames there have been
    int crash_frames;                   // How many more until the players can crash into each other again
    alien_data aliens[MAX_ALIENS];      // There is an array of aliens
    bool introduced[splitter + 1];      // Which kinds the player has met
    int thief_frames;                   // How many frames until another thief can come
    splinter splinters[MAX_SPLINTERS];  // What's left of the splitters
    item_data items[PLAYERS];           // Items spawn with aid the player. There can be as many at once as there are players
    bomb_data bombs[PLAYERS];           // The shots and flash from each player's last bomb to go off
    boss_data boss;                     // There is one boss at a time...
    boss_data partner;                  // ...until later on, when they come in pairs
    int fight;                          // How many boss fights there have been
    bool crowned;                       // Has the player killed the queen?
    int head_start;                     // How many seconds into the game it started (only on the test site)
    timer game_time;                     // Keeps track over overall game time
    timer score_timer;                  //this is used to increase the players score as time passes. This one will be reset each time the score is incrememted.
    high_score high_scores[MAX_HIGH_SCORES];
    high_score coop_scores[MAX_HIGH_SCORES]; // The best teams

} game_data;

game_data history[HISTORY]; //the last few frames of a game with two players




void load_resources()
//
// Load the game's resources
//
{
    load_bitmap_named("title", "title@2x.png");
   
    load_bitmap_named("background", "background@2x.png");
    load_bitmap_named("player", "player.png");
    load_bitmap_named("player2", "player2.png");
    load_bitmap_named("wreck", "wreck@2x.png");
    load_bitmap_named("wreck2", "wreck2@2x.png");
    load_bitmap_named("wreck_glow", "wreck_glow@2x.png");
    load_bitmap_named("playerbullet", "playerbullet.png");
    load_bitmap_named("playerbullet2", "playerbullet2.png");
    load_bitmap_named("bouncedbullet", "bouncedbullet.png");
    load_bitmap_named("alienbullet", "alienbullet.png");

    load_bitmap_named("shooter", "shooter.png");
    load_bitmap_named("charger", "charger.png");
    load_bitmap_named("stalker", "stalker.png");
    load_bitmap_named("thief", "thief@2x.png");
    load_bitmap_named("splitter", "splitter@2x.png");
    load_bitmap_named("splinter", "splinter@2x.png");
    load_bitmap_named("queen", "queen@2x.png");
    load_bitmap_named("queen_sac", "queen_sac@2x.png");
    load_bitmap_named("queen_sac_hit", "queen_sac_hit@2x.png");
    load_bitmap_named("queen_sac_burst", "queen_sac_burst@2x.png");
    load_bitmap_named("queen_gun", "queen_gun@2x.png");
    load_bitmap_named("queen_gun_shut", "queen_gun_shut@2x.png");
    load_bitmap_named("queen_gun_hit", "queen_gun_hit@2x.png");
    load_bitmap_named("queen_gun_dead", "queen_gun_dead@2x.png");
    load_bitmap_named("queen_heart", "queen_heart@2x.png");
    load_bitmap_named("queen_heart_hit", "queen_heart_hit@2x.png");
    load_bitmap_named("queen_ribs_left", "queen_ribs_left@2x.png");
    load_bitmap_named("queen_ribs_right", "queen_ribs_right@2x.png");
    load_bitmap_named("queen_shot", "queen_shot@2x.png");
    load_bitmap_named("crown", "crown@2x.png");

    load_bitmap_named("ammo", "ammo.png");
    load_bitmap_named("small_shield", "small_shield.png");
    load_bitmap_named("shield", "shield.png");
    load_bitmap_named("revive", "revive@2x.png");
    load_bitmap_named("revive_lit", "revive_lit@2x.png");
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
    load_sound_effect_named("steal", "steal.wav");
    load_sound_effect_named("revive", "revive.wav");
    load_sound_effect_named("hit_metal1", "hit_metal1.wav");
    load_sound_effect_named("hit_metal2", "hit_metal2.wav");
    load_sound_effect_named("hit_metal3", "hit_metal3.wav");
    load_sound_effect_named("hit_flesh1", "hit_flesh1.wav");
    load_sound_effect_named("hit_flesh2", "hit_flesh2.wav");
    load_sound_effect_named("hit_flesh3", "hit_flesh3.wav");
    load_sound_effect_named("roar", "roar.wav");
    load_sound_effect_named("hatch", "hatch.wav");
    load_sound_effect_named("victory", "victory.wav");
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

int living_players(const game_data *game)
{
    int i;
    int result = 0;

    for (i = 0; i < game->player_count; i++)
    {
        if (game->players[i].alive) result ++;
    }
    return result;
}

const player_data *mate_of(const game_data *game, const player_data *player)
//only makes sense when there are two
{
    return &game->players[1 - player->number];
}

const player_data *nearest_player(const game_data *game, float x, float y)
//which of the living players is closest to this spot?
{
    int i;
    float distance;
    float best = 1000000;
    const player_data *result = &game->players[0];

    for (i = 0; i < game->player_count; i++)
    {
        distance = hypot(game->players[i].x + 43 - x, game->players[i].y + 44 - y);
        if (game->players[i].alive && distance < best)
        {
            best = distance;
            result = &game->players[i];
        }
    }
    return result;
}

const player_data *boss_target(const game_data *game, const boss_data *boss)
//a boss goes for one player for a while and then the other. The worm swaps between its lunges.
{
    int turn = boss->kind == worm_boss ? boss->worm.moves / 3 : boss->frames / 150;
    const player_data *target = &game->players[turn % game->player_count];

    if (!target->alive && game->player_count > 1)
    {
        target = mate_of(game, target);
    }
    return target;
}

const game_data *seen_by(const game_data *game, const player_data *player)
//The second player is on another computer, so by the time they dodge something, the host has moved on by a few frames.
//To be fair to them, whether something hit them gets decided by what was on their screen at the time, not by where everything is now.
{
    int behind = game->frame - player->seen_frame;

    if (player->number == 0 || player->seen_frame <= 0 || behind <= 0 || behind >= HISTORY)
    {
        return game;
    }
    return &history[player->seen_frame % HISTORY];
}

bool someone_is_down(const game_data *game)
//is there a wreck that could be brought back?
{
    int i;

    for (i = 0; i < game->player_count; i++)
    {
        if (game->players[i].here && !game->players[i].alive) return living_players(game) > 0;
    }
    return false;
}

bool revive_is_about(const game_data *game)
//one at a time is enough
{
    int i;

    for (i = 0; i < game->player_count; i++)
    {
        if (game->players[i].has_revive || (game->items[i].active && game->items[i].kind == revive)) return true;
    }
    return false;
}

int for_players(int health, const game_data *game)
//the bosses are tougher when there are two players
{
    return game->player_count > 1 ? round(health * COOP_HEALTH) : health;
}

bool has_bounced(const bullet *shot)
//player bullets only ever go down the screen after bouncing off the worm's head or the queen's armour
{
    return shot->dy < 0;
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
        case thief: result = bitmap_named("thief");
                    break;
        case splitter: result = bitmap_named("splitter");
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

alien_data random_alien()
//
// Generate a random alien
//
{
    int i;

    alien_data result;

    result.alive = false;
    result.leaving = false;
    result.seen = false;
    result.frames = 0;
    result.carrying = false;

    result.kind = charger; //until it turns up. See choose_alien_kind()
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


int kind_time(alien_kind kind)
//how many seconds into the game each kind of alien turns up
{
    switch (kind)
    {
        case shooter: return SHOOTER_TIME;
        case stalker: return STALKER_TIME;
        case thief: return THIEF_TIME;
        case splitter: return SPLITTER_TIME;
        default: return 0;
    }
}

void setup_aliens(alien_data aliens[], int per_wave, int head_start)
//
// Initialise all of the aliens in the game
// 
{
    int i;

    for (i = 0; i < per_wave; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = i * 10 / per_wave + rnd_upto(4) + 2; //first wave - between 2 and 13 seconds, because it's only chargers and they don't stay long
    }

    for (i = i; i < per_wave*2; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(35) + 25; //second wave - random spawn time between 25 and 59 seconds
    }

    for (i = i; i < per_wave*3; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(60) + 60; //third wave - random spawn time between 60 and 119 seconds
    }

    for (i = i; i < per_wave*4; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = rnd_upto(30) + 120; //fourth wave random spawn time between 120 and 149 seconds
    }

    for (i = i; i < per_wave*4 + EXTRA_ALIENS; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = ENDLESS_TIME + (i - per_wave*4) * 2 * WAVE_TIME + rnd_upto(WAVE_TIME); //one more every second wave from wave 5
    }

    for (i = 0; i < per_wave*4 + EXTRA_ALIENS && head_start > 0; i++) //starting part of the way through, the earlier ones turn up in the first few seconds
    {
        aliens[i].spawn_time = aliens[i].spawn_time > head_start ? aliens[i].spawn_time - head_start : rnd_upto(8);
    }

    for (i = per_wave*4 + EXTRA_ALIENS; i < MAX_ALIENS; i++)
    {
        aliens[i] = random_alien();
        aliens[i].spawn_time = NEVER; //only there when there are two players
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
        case revive: result = bitmap_named("revive");
                    break;

        default: result = 0;
    }
    return result;
}

void reset_item(item_data *item)
//
// Get rid of a pickup, and start waiting for the next one
// 
{
    item->active = false;
    item->kind = ammo; //until it turns up. See choose_item_kind()
    item->bmp = item_bitmap(item->kind);
    item->spawn_time = ITEM_GAP;
    if (!item->item_timer)
    {
        item->item_timer = create_timer();
        start_timer(item->item_timer);
    }
    reset_timer(item->item_timer);
}

item_kind choose_item_kind(const game_data *game, bool boss_fight)
//what should the next pickup be?
{
    if (someone_is_down(game) && !revive_is_about(game) && rnd_upto(100) < REVIVE_CHANCE)
    {
        return revive;
    }
    if (boss_fight && rnd_upto(4) > 0) //the players need the ammo
    {
        return ammo;
    }
    if (rnd_upto(100) < bomb_chance)
    {
        return bomb;
    }
    return (item_kind) rnd_upto(2); //random chance for a shield or ammo to spawn
}

void setup_player(player_data *player, int number, int count)
//initiliase the player record with all the required data.
{
    int i;

    player->number = number;
    player->here = true;
    player->alive = true;
    player->seen_frame = 0;
    player->safe_frames = count > 1 ? SAFE_FRAMES : 0; //so that they don't crash into each other before they've started
    player->friendly_frames = 0;
    player->has_revive = false;
    player->wreck_x = 0;
    player->wreck_y = 0;
    player->wreck_dx = 0;
    player->wreck_dy = 0;
    player->wreck_angle = 0;

    player->bmp = bitmap_named(number == 0 ? "player" : "player2");
    player->x = round(screen_width() * (number + 1) / (count + 1) - bitmap_width(player->bmp) / 2);
    player->y = screen_height() - bitmap_height(player->bmp);
    player->ammo = start_ammo;
    player->shield = start_shields;
    player->bombs = start_bombs;
    player->shield_frames = 0;
    player->bomb_frames = 0;
    for (i = no_power; i <= bomb_factory; i++)
    {
        player->powers[i] = i != no_power && (start_powers >> (i - 1)) & 1;
    }
    player->fire_cooldown = 0;
    player->fire_pressed = false;
    player->fire_blocked = false;

    for (i = 0; i < MAX_BULLETS; i++)
    {
        player->player_bullet[i] = setup_bullet(true);
        player->player_bullet[i].bmp = bitmap_named(number == 0 ? "playerbullet" : "playerbullet2");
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

void clear_touches(boss_data *boss)
{
    int i;

    for (i = 0; i < PLAYERS; i++)
    {
        boss->touch_frames[i] = 0;
    }
}

void setup_eye(boss_data *boss, const game_data *game)
//turn the boss into the eye, waiting above the screen
{
    int i;
    static bitmap blades[BOSS_FRAMES]; //only made once, however many games get played

    boss->kind = eye_boss;
    boss->x = screen_width()/2;
    boss->y = -bitmap_height(bitmap_named("boss"));
    boss->dx = 2;
    boss->health = for_players(BOSS_HEALTH, game);
    boss->most_health = boss->health;
    boss->hurt_frames = 0;
    boss->rage_frames = 0;
    clear_touches(boss);
    boss->angle = 0;

    for (i = 0; i < BOSS_FRAMES; i++)
    {
        if (!blades[i])
        {
            blades[i] = rotate_scale_bitmap(bitmap_named("boss"), i * BOSS_FRAME_DEGREES, 1);
        }
        boss->blades[i] = blades[i];
    }
}

void setup_queen(boss_data *boss, const game_data *game)
//turn the boss into the queen, waiting above the screen
{
    int i;
    queen_data *queen = &boss->queen;

    boss->kind = queen_boss;
    boss->x = screen_width()/2;
    boss->y = -bitmap_height(bitmap_named("queen"))/2 - 10;
    boss->dx = 1;
    boss->hurt_frames = 0;
    boss->rage_frames = 0;
    clear_touches(boss);
    boss->angle = 0;
    boss->health = 0;

    queen->x = boss->x;
    queen->stage = queen_sacs;
    queen->stage_frames = 0;
    queen->hatching = -1;
    queen->hatch_frames = 30;
    queen->ribs = 0;
    for (i = 0; i < QUEEN_PARTS; i++)
    {
        queen->health[i] = for_players(i < QUEEN_SACS ? SAC_HEALTH : i < QUEEN_HEART ? GUN_HEALTH : HEART_HEALTH, game);
        queen->hurt_frames[i] = 0;
        boss->health += queen->health[i];
    }
    queen->heart_health = queen->health[QUEEN_HEART];
    boss->most_health = boss->health;
}

void setup_boss(boss_data *boss, const game_data *game)
//the boss waits until its time comes
{
    int i;

    setup_eye(boss, game);
    boss->state = boss_waiting;
    boss->frames = 0;
    boss->reward = BOSS_REWARD;
    for (i = 0; i < PLAYERS; i++)
    {
        boss->choice_count[i] = 0;
        boss->picked[i] = no_power;
        boss->hovered[i] = -1;
        boss->chosen[i] = false;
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

void setup_worm(boss_data *boss, const game_data *game)
//turn the boss into the worm, stretched out in a line off the left of the screen.
{
    int i;
    worm_data *worm = &boss->worm;

    boss->kind = worm_boss;
    boss->hurt_frames = 0;
    clear_touches(boss);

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
    worm->piece_health = for_players(WORM_PIECE_HEALTH, game);
    worm->head_health = for_players(WORM_HEAD_HEALTH, game);
    boss->health = WORM_PIECES * worm->piece_health + worm->head_health;
    boss->most_health = boss->health;

    for (i = 0; i < TRAIL_POINTS; i++)
    {
        //the points go backwards from the newest, wrapping around the end of the array
        worm->trail_x[(TRAIL_POINTS - i) % TRAIL_POINTS] = worm->x - i * TRAIL_STEP;
        worm->trail_y[(TRAIL_POINTS - i) % TRAIL_POINTS] = worm->y;
    }

    for (i = 0; i < worm->piece_count; i++)
    {
        worm->pieces[i].health = worm->piece_health;
        worm->pieces[i].hurt_frames = 0;
        worm->pieces[i].distance = WORM_NECK + i * WORM_SPACING;
    }
}

void setup_game(game_data *game, int players)
//
// Initialise the game data
//
{
    int i;

    game->player_count = players;
    game->frame = 0;
    game->crash_frames = 0;
    game->score = 0;
    game->wave = 1;
    game->game_time = create_timer();
    game->score_timer = create_timer();
    start_timer(game->game_time);
    start_timer(game->score_timer);
    game->head_start = start_seconds;
    game->fight = start_fight;
    game->crowned = false;
    setup_aliens(game->aliens, players > 1 ? COOP_WAVE_ALIENS : WAVE_ALIENS, game->head_start);
    for (i = shooter; i <= splitter; i++)
    {
        game->introduced[i] = game->head_start > kind_time(i) + 5;
    }
    game->thief_frames = 0;
    for (i = 0; i < MAX_SPLINTERS; i++)
    {
        game->splinters[i].active = false;
    }
    for (i = 0; i < PLAYERS; i++)
    {
        game->items[i].item_timer = 0;
        reset_item(&game->items[i]);
        setup_bomb(&game->bombs[i]);
        setup_player(&game->players[i], i, players);
    }
    if (players > 1)
    {
        game->items[1].spawn_time = ITEM_GAP / 2; //so that they take turns instead of coming in pairs
    }
    setup_boss(&game->boss, game);
    setup_boss(&game->partner, game);
   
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

float alien_speed(int wave)
//how many times faster than usual the aliens are. This keeps going up, so that nobody can last forever
{
    return wave > 4 ? 1 + (wave - 4) * WAVE_SPEED_UP : 1;
}

bool ready_to_spawn(const alien_data *alien, int wave)
//has the alien been gone for long enough to come back?
{
    float seconds = timer_ticks(alien->alien_timer)/1000;

    if (wave > 4 && alien->spawn_time <= LONGEST_RESPAWN) //any longer than this, and it's waiting for its first wave
    {
        seconds = seconds * (1 + (wave - 4) * WAVE_RESPAWN_UP);
    }
    return seconds > alien->spawn_time;
}

void fire_alien_bullet(bullet b[], alien_data *alien, int wave)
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
            b[i].dy = round((rnd_upto(10) + 5) * alien_speed(wave));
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

void kill_player(player_data *player)
//kill the player if they are hit and have no shield up. What's left of their ship floats off.
{
    float direction = rnd_upto(360) * DEGREES_TO_RADIANS;

    play_sound_effect_named("explosion");
    player->alive = false;
    player->has_revive = false;
    player->wreck_x = player->x + bitmap_width(player->bmp)/2;
    player->wreck_y = player->y + bitmap_height(player->bmp)/2;
    player->wreck_dx = cos(direction) * WRECK_SPEED;
    player->wreck_dy = sin(direction) * WRECK_SPEED;
    player->wreck_angle = 0;
    player->down_frames = 0;
}

void read_controls(controls *c)
//what is the player at this computer doing?
{
    static bool fire_key_held = false; //was the fire key already down last frame?
    static bool bomb_key_held = false; //and the bomb key?
    bool fire_key, bomb_key;

    process_events();

    //left click or space fires, and right click, control or command sets off a bomb. Holding a key down only counts once.
    fire_key = key_down(VK_SPACE);
    bomb_key = key_down(VK_LCTRL) || key_down(VK_RCTRL) || key_down(VK_LMETA) || key_down(VK_RMETA);

    c->mouse_x = round(mouse_x());
    c->mouse_y = round(mouse_y());
    c->fire_held = mouse_down(LEFT_BUTTON) || fire_key;
    c->fire_pressed = mouse_clicked(LEFT_BUTTON) || (fire_key && !fire_key_held);
    c->bomb_pressed = mouse_clicked(RIGHT_BUTTON) || (bomb_key && !bomb_key_held);
    c->frame = 0;

    fire_key_held = fire_key;
    bomb_key_held = bomb_key;

    if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
    //allow toggle of full screen with ALT + ENTER
    {
        toggle_full_screen();
    }
}

int keep_between(int low, int value, int high)
{
    return value < low ? low : value > high ? high : value;
}

void control_ship(player_data *player, bomb_data *bomb, const controls *c, bool can_shoot)
{
    //the ship goes to the mouse, but always stays on the screen. Without this, that player can
    //hide half of their ship off the screen to dodge bullets
    player->x = keep_between(0, c->mouse_x - bitmap_width(player->bmp)/2, screen_width() - bitmap_width(player->bmp));
    player->y = keep_between(0, c->mouse_y - bitmap_height(player->bmp)/2, screen_height() - bitmap_height(player->bmp));
    player->seen_frame = c->frame;
    player->fire_pressed = c->fire_pressed;

    if (player->fire_cooldown > 0)
    {
        player->fire_cooldown --;
    }

    if (!can_shoot || player->fire_blocked)
    {
        //no shooting while there's a power-up to choose, or with the press that picked it
        if (!c->fire_held)
        {
            player->fire_blocked = false;
        }
    }
    else if (player->powers[rapid_fire])
    {
        //keeps firing for as long as the button or key is held
        if ((c->fire_held || c->fire_pressed) && player->fire_cooldown == 0)
        {
            fire_player_bullet(player->player_bullet, player);
            player->fire_cooldown = RAPID_FIRE_FRAMES;
        }
    }
    else if (player->fire_pressed)
    {
        fire_player_bullet(player->player_bullet, player);
    }

    if (can_shoot && c->bomb_pressed)
    {
        fire_bomb(bomb, player);
    }
}

void handle_input(game_data *game)
{
    controls c;
    bool can_shoot = game->boss.state != boss_reward;
    player_data *joined = &game->players[1];

    read_controls(&c);
    if (game->players[0].alive)
    {
        control_ship(&game->players[0], &game->bombs[0], &c, can_shoot);
    }

    if (game->player_count > 1)
    {
        if (!coop_read_controls(&c))
        {
            if (joined->alive)
            {
                kill_player(joined); //they've lost their connection
            }
            joined->here = false;
        }
        else
        {
            joined->here = true; //if they had gone and come back, they start off as a wreck
            if (joined->alive)
            {
                control_ship(joined, &game->bombs[1], &c, can_shoot);
            }
        }
    }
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

bitmap wreck_bitmap(const player_data *player)
//what's left of their ship, turned as far as it has spun. Each angle is only made once
{
    static bitmap turned[PLAYERS][WRECK_ANGLES];
    int angle = (int) round(player->wreck_angle * WRECK_ANGLES / 360) % WRECK_ANGLES;

    if (angle < 0)
    {
        angle += WRECK_ANGLES;
    }
    if (!turned[player->number][angle])
    {
        turned[player->number][angle] = rotate_scale_bitmap(bitmap_named(player->number == 0 ? "wreck" : "wreck2"), angle * 360.0 / WRECK_ANGLES, 1);
    }
    return turned[player->number][angle];
}

void draw_wreck(const player_data *player, bool glowing)
//glowing is for when the other player has a revive, so this is what they have to touch
{
    if (glowing && (int) (player->wreck_angle / 12) % 3 != 0)
    {
        draw_centred(bitmap_named("wreck_glow"), player->wreck_x, player->wreck_y);
    }
    draw_centred(wreck_bitmap(player), player->wreck_x, player->wreck_y);
}

void draw_player(const player_data *player, bool own)
//render the player and any active bullets. own is for whoever is going to see it
{
    int i;
    const bullet *shot;

    if (player->alive)
    {
        coop_own_ship(own, player->x, player->y);
        if (player->shield > 0 || (player->safe_frames / 8) % 2 == 1) //it blinks when nothing can hurt them
        {
            draw_bitmap_named("shield", player->x - 18, player->y - 10);
        }
        draw_bitmap(player->bmp, player->x, player->y);
        coop_own_ship(false, 0, 0);
    }

    for (i = 0; i < MAX_BULLETS; i++)
    {
        shot = &player->player_bullet[i];
        if (shot->active)
        {
            draw_bitmap(has_bounced(shot) ? bitmap_named("bouncedbullet") : shot->bmp, shot->x, shot->y); //red, because it hurts now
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
        //and a revive beats like a heart
        if (item.kind == revive && (timer_ticks(item.item_timer) % 900 < 130 || (timer_ticks(item.item_timer) % 900 > 230 && timer_ticks(item.item_timer) % 900 < 360)))
        {
            draw_bitmap_named("revive_lit", item.x, item.y);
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

int game_seconds(const game_data *game)
//how long the game has been going, not counting boss fights
{
    return timer_ticks(game->game_time)/1000 + game->head_start;
}

int fight_time(int fight)
//how many seconds into the game a boss fight starts, counting them from 0
{
    return fight == 0 ? boss_time : worm_time + (fight - 1) * FIGHT_GAP;
}

bool boss_is_attacking(const boss_data *boss)
{
    return boss->state == boss_arriving || boss->state == boss_fighting;
}

bool boss_is_here(const boss_data *boss)
//is the boss taking over the screen? No normal aliens while it is
{
    return boss->state != boss_waiting && boss->state != boss_beaten;
}

bool boss_is_angry(const boss_data *boss)
{
    return boss->health <= boss->most_health/2;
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

void draw_choices(const boss_data *boss, int viewer)
//render the power-ups to choose from, bobbing gently, with what they do. The one the player is on is bigger.
{
    static bitmap big[bomb_factory + 1]; //only made once
    int i;
    int count = boss->chosen[viewer] ? 0 : boss->choice_count[viewer];
    char points[12];

    sprintf(points, "+%d", boss->reward);
    draw_text_centred(boss->frames < 90 || count == 0 ? points : "CHOOSE ONE", ColorYellow, 60, screen_width()/2, 110);
    if (boss->frames > POWER_FLY_FRAMES && count > 0)
    {
        draw_text_centred("Fly onto one and press Space", ColorWhite, 20, screen_width()/2, 185);
    }
    if (boss->picked[viewer] != no_power && boss->chosen[viewer])
    {
        draw_text_centred(power_name(boss->picked[viewer]), ColorYellow, 40, screen_width()/2, 200);
        draw_text_centred("Waiting for your mate to choose", ColorWhite, 20, screen_width()/2, 255);
    }

    for (i = 0; i < count; i++)
    {
        const power_up *choice = &boss->choices[viewer][i];
        bool hovered = i == boss->hovered[viewer];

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

void draw_count(const char *icon, int count, power_kind power, int frames_left, const player_data *player, int y)
//render how many the player has of something. If they have the power-up that goes with it, that's beside it, with the seconds until the next free one
{
    static bitmap icons[bomb_factory + 1]; //small versions of the power-ups, only made once
    char text[12];

    draw_bitmap_named(icon, 5, y);
    sprintf(text, "%d", count);
    draw_text(text, ColorYellow, load_font("retro.ttf", 24), 50, y);

    if (player->powers[power])
    {
        if (!icons[power])
        {
            icons[power] = rotate_scale_bitmap(power_bitmap(power), 0, 0.55);
        }
        draw_bitmap(icons[power], 92, y);
        if (frames_left > 0)
        {
            sprintf(text, "%ds", frames_left / 60 + 1);
            draw_text(text, ColorGrey, load_font("retro.ttf", 24), 131, y);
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
        else if (worm->pieces[i].health <= worm->piece_health/2)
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

bitmap sac_bitmap(const queen_data *queen, int sac)
//a sac swells up when it's about to hatch. Each size is only made once
{
    static bitmap sizes[6];
    int size;

    if (queen->hurt_frames[sac] > 0)
    {
        return bitmap_named("queen_sac_hit");
    }
    if (queen->hatching != sac)
    {
        return bitmap_named("queen_sac");
    }
    size = queen->hatch_frames * 5 / HATCH_FRAMES;
    size = size > 5 ? 5 : size;
    if (!sizes[size])
    {
        sizes[size] = rotate_scale_bitmap(bitmap_named("queen_sac"), 0, 1 + size * 0.05);
    }
    return sizes[size];
}

void draw_queen(const boss_data *boss)
{
    static bitmap beat; //her heart, a bit bigger
    int i;
    const char *name;
    const queen_data *queen = &boss->queen;
    int x = boss->x;
    int y = boss->y;

    if (boss->state == boss_dying)
    {
        x += rnd_upto(7) - 3;
        y += rnd_upto(7) - 3;
    }
    draw_centred(bitmap_named("queen"), x, y);

    for (i = 0; i < QUEEN_SACS; i++)
    {
        draw_centred(queen->health[i] > 0 ? sac_bitmap(queen, i) : bitmap_named("queen_sac_burst"), x + QUEEN_PART_X[i], y + QUEEN_PART_Y[i]);
    }

    for (i = QUEEN_SACS; i < QUEEN_HEART; i++)
    {
        name = "queen_gun";
        if (queen->health[i] <= 0) name = "queen_gun_dead";
        else if (queen->stage == queen_sacs || queen->stage_frames < 30) name = "queen_gun_shut";
        else if (queen->hurt_frames[i] > 0) name = "queen_gun_hit";
        draw_centred(bitmap_named(name), x + QUEEN_PART_X[i], y + QUEEN_PART_Y[i]);
    }

    if (!beat)
    {
        beat = rotate_scale_bitmap(bitmap_named("queen_heart"), 0, 1.08);
    }
    if (boss->state == boss_dying ? (boss->frames / 5) % 2 == 0 : queen->hurt_frames[QUEEN_HEART] > 0)
    {
        draw_centred(bitmap_named("queen_heart_hit"), x, y + QUEEN_PART_Y[QUEEN_HEART]);
    }
    else
    {
        draw_centred(boss->frames % 40 < 8 || (boss->frames % 40 > 13 && boss->frames % 40 < 20) ? beat : bitmap_named("queen_heart"), x, y + QUEEN_PART_Y[QUEEN_HEART]);
    }
    draw_centred(bitmap_named("queen_ribs_left"), x - 26 - queen->ribs, y + QUEEN_PART_Y[QUEEN_HEART]);
    draw_centred(bitmap_named("queen_ribs_right"), x + 26 + queen->ribs, y + QUEEN_PART_Y[QUEEN_HEART]);

    if (boss->state == boss_arriving)
    {
        draw_text_centred("THE QUEEN", ColorRed, 72, screen_width()/2, 330);
    }
}

void draw_victory(const boss_data *boss)
//the player has killed the queen
{
    static bitmap big_crown;
    char points[12];

    if (!big_crown)
    {
        big_crown = rotate_scale_bitmap(bitmap_named("crown"), 0, 4);
    }
    sprintf(points, "+%d", boss->reward);
    draw_centred(big_crown, screen_width()/2, 90 + sin(boss->frames * 0.05) * 6);
    draw_text_centred("THE QUEEN IS DEAD", ColorYellow, 60, screen_width()/2, 160);
    draw_text_centred(points, ColorWhite, 48, screen_width()/2, 235);
    if (boss->frames > 120)
    {
        draw_text_centred("Now see how long you can last", ColorWhite, 24, screen_width()/2, 310);
    }
}

void draw_boss(const boss_data *boss, const player_data *target, int viewer, int bar_y)
//render the boss, its shots and its health. target is who it's looking at, viewer is whose screen this is, and bar_y is how far down it the health bar goes
{
    int i;
    bitmap shot = bitmap_named(boss->kind == queen_boss ? "queen_shot" : boss->kind == worm_boss ? "worm_shot" : "boss_shot");
    int bar = boss->kind == queen_boss ? 460 : 300; //how long its health bar is
    int scatter;

    if (boss->state == boss_warning)
    {
        if ((boss->frames / 20) % 2 == 0)
        {
            draw_text("WARNING", ColorRed, load_font("retro.ttf", 60), left_edge() + 295, 230);
        }
    }
    else if (boss->state == boss_reward)
    {
        if (boss->kind == queen_boss)
        {
            draw_victory(boss);
        }
        else
        {
            draw_choices(boss, viewer);
        }
    }
    else if (boss_is_here(boss) && boss->state != boss_gone)
    {
        if (boss->kind == worm_boss)
        {
            draw_worm(boss);
        }
        else if (boss->kind == queen_boss)
        {
            draw_queen(boss);
        }
        else
        {
            draw_eye_boss(boss, target);
        }

        if (boss->state == boss_dying && boss->kind == queen_boss)
        {
            //all over her, then one last flash
            for (i = 0; i < 9; i++)
            {
                scatter = ((boss->frames + i * 2) / 18 + 1) * 73 + i * 151; //each one stays put for a moment, then goes off somewhere else
                draw_centred(bitmap_named("blast"), boss->x + (scatter * scatter * 31 + scatter * 17) % 680 - 340, boss->y + (scatter * scatter * 13 + scatter * 89) % 230 - 115);
            }
            if (boss->frames > QUEEN_DYING_FRAMES - 25)
            {
                fill_rectangle(((color) ((boss->frames - QUEEN_DYING_FRAMES + 25) * 10) << 24) | 0xFFFFFF, 0, 0, screen_width(), screen_height());
            }
        }
        else if (boss->state == boss_dying)
        {
            //it goes up in a string of blasts
            for (i = 0; i < 3; i++)
            {
                draw_centred(bitmap_named("blast"), boss->x + (((boss->frames / 7 + 1) * (i * 53 + 71)) % 180) - 90, boss->y + (((boss->frames / 7 + 1) * (i * 37 + 97)) % 180) - 90);
            }
        }
        else
        {
            fill_rectangle(ColorGrey, screen_width()/2 - bar/2 - 2, bar_y, bar + 4, 16);
            fill_rectangle(ColorBlack, screen_width()/2 - bar/2, bar_y + 2, bar, 12);
            fill_rectangle(ColorRed, screen_width()/2 - bar/2, bar_y + 2, bar * boss->health / boss->most_health, 12);
        }
    }
    else if (boss->state == boss_beaten && boss->frames < 120)
    {
        draw_text_centred(power_name(boss->picked[viewer]), ColorYellow, 60, screen_width()/2, 130);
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

bitmap splinter_bitmap(const splinter *piece)
//it points the way it's going. Each angle is only made once
{
    static bitmap turned[SPLINTER_ANGLES];
    float degrees = piece->heading - 90; //the picture points down
    int angle = (int) round(degrees * SPLINTER_ANGLES / 360) % SPLINTER_ANGLES;

    if (angle < 0)
    {
        angle += SPLINTER_ANGLES;
    }
    if (!turned[angle])
    {
        turned[angle] = rotate_scale_bitmap(bitmap_named("splinter"), angle * 360.0 / SPLINTER_ANGLES, 1);
    }
    return turned[angle];
}

void draw_splinters(const splinter splinters[])
{
    int i;

    for (i = 0; i < MAX_SPLINTERS; i++)
    {
        if (splinters[i].active)
        {
            draw_centred(splinter_bitmap(&splinters[i]), splinters[i].x, splinters[i].y);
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
        if (alien.kind == thief && alien.carrying) //held between its pincers
        {
            draw_centred(item_bitmap(alien.loot), alien.x + bitmap_width(alien.bmp)/2, alien.y + bitmap_height(alien.bmp) - 8);
        }
    }

    for (i = 0; i < MAX_BULLETS; i++)
    {
        if (alien.alien_bullet[i].active)
        {
            draw_bitmap(alien.alien_bullet[i].bmp, alien.alien_bullet[i].x, alien.alien_bullet[i].y);
        }
    }
}

void draw_coop_messages(const game_data *game, const player_data *me)
//what each of two players needs to know about the other
{
    const player_data *mate = mate_of(game, me);
    int y = 62;

    if (!me->alive)
    {
        draw_text_centred("YOU'RE DOWN", ColorRed, 48, screen_width()/2, y);
        draw_text_centred(mate->has_revive ? "Your mate has a revive! Now they have to touch your wreck" : "Your mate has to find a revive, then touch your wreck", ColorWhite, 20, screen_width()/2, y + 54);
    }
    else if (!mate->alive && me->has_revive)
    {
        draw_text_centred("TOUCH THE WRECK", ColorWhite, 32, screen_width()/2, y);
    }
    else if (!mate->alive && mate->here && mate->down_frames < MESSAGE_FRAMES) //the page says so if they've dropped out
    {
        draw_text_centred("YOUR MATE'S DOWN", ColorWhite, 32, screen_width()/2, y);
        draw_text_centred("Look for a revive", ColorWhite, 20, screen_width()/2, y + 36);
    }
    else if (game->frame < 240)
    {
        draw_text_centred(me->number == 0 ? "You're the blue ship" : "You're the green ship", me->number == 0 ? ColorBlue : ColorGreen, 32, screen_width()/2, 230);
    }
}

void draw_game(const game_data *game, int viewer)
//the the main game, including the background, score and stats. viewer is which player's screen it's for
{
    int i;
    const player_data *me = &game->players[viewer];
    const player_data *other;

    char strscore[12];
    char strtime[20];
    int hundredths = timer_ticks(game->game_time)/10 + game->head_start * 100;
    char strwave[12];

    //sprintf converts integers in the game data struct to strings and stores them in the array of character variables declared above.
    //we can them use them to draw text to the GUI as per below.
    sprintf(strscore, "%d", game->score);
    sprintf(strtime, "%02d:%02d:%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    sprintf(strwave, "%d", game->wave);
    
    clear_screen_to(ColorBlack);
    draw_backdrop("background");

    for (i = 0; i < game->player_count; i++)
    {
        other = &game->players[i];
        draw_bomb (game->bombs[i]);
        if (!other->alive && other->here && game->player_count > 1)
        {
            draw_wreck(other, mate_of(game, other)->has_revive);
        }
    }
    for (i = 0; i < game->player_count; i++) //the viewer's own ship goes on top
    {
        other = &game->players[(viewer + 1 + i) % game->player_count];
        draw_player(other, other == me && game->player_count > 1);
    }
    for (i = 0; i < game->player_count; i++)
    {
        draw_items (game->items[i]);
    }
    
    for (i = 0; i < MAX_ALIENS; i++)
    {    
            draw_aliens(game->aliens[i]);
    }

    draw_splinters(game->splinters);

    draw_boss(&game->partner, boss_target(game, &game->partner), viewer, 28);
    draw_boss(&game->boss, boss_target(game, &game->boss), viewer, 8);

    draw_text("Score: ",  ColorYellow, load_font("retro.ttf", 24), 0, 0);
    draw_text(strscore, ColorYellow, load_font("retro.ttf", 24), 90, 0);
    
    draw_count("small_shield", me->shield, auto_shield, me->shield_frames > 0 ? AUTO_SHIELD_FRAMES - me->shield_frames : 0, me, 474);
    draw_count("ammo", me->ammo, rapid_fire, 0, me, 512);
    draw_count(me->bombs > 0 ? "bomb_lit" : "bomb", me->bombs, bomb_factory, me->bomb_frames > 0 ? BOMB_FACTORY_FRAMES - me->bomb_frames : 0, me, 550); //its light is on when there's one ready to fire
    if (me->has_revive)
    {
        draw_bitmap_named((game->frame / 12) % 2 == 0 ? "revive_lit" : "revive", 5, 436);
    }
    if (game->player_count > 1)
    {
        draw_coop_messages(game, me);
    }
    if (game->crowned)
    {
        draw_bitmap_named("crown", 98 + strlen(strscore) * 12, 0);
    }

    draw_text("Timer: ",  ColorYellow, load_font("retro.ttf", 24), screen_width() - 186, 550);
    draw_text(strtime, ColorYellow, load_font("retro.ttf", 24), screen_width() - 102, 550);
    draw_text("Wave: ",  ColorYellow, load_font("retro.ttf", 24), screen_width() - 186, 570);
    draw_text(strwave, ColorYellow, load_font("retro.ttf", 24), screen_width() - 102, 570);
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

void update_shooter(alien_data *shooter, int wave)
//update the shooter alien kind.
{
    if(!shooter->alive)
    {
        if(ready_to_spawn(shooter, wave))
        //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            shooter->alive = true;
            shooter->dx = round((rnd() * 20 - 10) * alien_speed(wave));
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
       
       if ((timer_ticks(shooter->alien_timer)/1000) * alien_speed(wave) > shooter->bullet_cooldown)
       {
            fire_alien_bullet(shooter->alien_bullet, shooter, wave);
            reset_timer(shooter->alien_timer);

       }

    }

}

void update_charger(alien_data *charger, int wave)
//update the charger alien kind.
{

    if(!charger->alive)
    {
        if(ready_to_spawn(charger, wave))
        //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            charger->alive = true;
            charger->y = -bitmap_height(charger->bmp);
            charger->x = rnd_upto(screen_width() - bitmap_width(charger->bmp));
            charger->dy = round((rnd_upto(10) + 5) * alien_speed(wave));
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

void update_stalker(alien_data *stalker, const player_data *player, int wave)
{
//update the stalker alien kind.

    if(!stalker->alive)
    {
        if(ready_to_spawn(stalker, wave))
         //If not alive, spawn if game timer exceeds spawn timer and assign it's location and movement
        {
            stalker->alive = true;
            stalker->y = -bitmap_height(stalker->bmp);
            stalker->x = rnd_upto(screen_width() - bitmap_width(stalker->bmp));
            stalker->dx = round((rnd_upto(3) + 1) * alien_speed(wave));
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

void choose_thief_target(alien_data *alien, const game_data *game)
//anywhere on the screen, as long as it's a decent way from where it is now. It's after pickups, not a fight, so it stays clear of the player.
{
    int tries = 0;
    const player_data *player;

    do
    {
        alien->target_x = rnd_upto(screen_width() - bitmap_width(alien->bmp));
        alien->target_y = rnd_upto(screen_height() - bitmap_height(alien->bmp));
        player = nearest_player(game, alien->target_x + 42, alien->target_y + 42);
        tries ++;
    } while (tries < 10 && (hypot(alien->target_x - alien->x, alien->target_y - alien->y) < 200 || hypot(alien->target_x - player->x, alien->target_y - player->y) < 180));
}

item_data *thief_wants(game_data *game, const alien_data *alien)
//the closest pickup that has been out for long enough, if there is one
{
    int i;
    float distance;
    float best = 1000000;
    item_data *result = 0;

    for (i = 0; i < game->player_count; i++)
    {
        distance = hypot(game->items[i].x - alien->x, game->items[i].y - alien->y);
        if (game->items[i].active && timer_ticks(game->items[i].item_timer) > THIEF_WAIT && distance < best)
        {
            best = distance;
            result = &game->items[i];
        }
    }
    return result;
}

void update_thief(alien_data *alien, game_data *game)
//it floats all over the screen until there's a pickup, then races the player to it and carries it off.
//Whatever it gets is gone for good, even if it's shot on the way out.
{
    float across, down, distance;
    float speed = THIEF_SPEED * alien_speed(game->wave);
    item_data *item = thief_wants(game, alien);

    if (!alien->alive)
    {
        if (ready_to_spawn(alien, game->wave))
        {
            alien->alive = true;
            alien->carrying = false;
            alien->frames = 0;
            alien->x = rnd_upto(screen_width() - bitmap_width(alien->bmp));
            alien->y = -bitmap_height(alien->bmp);
            choose_thief_target(alien, game);
            reset_timer(alien->alien_timer);
        }
        return;
    }

    alien->frames ++;

    if (alien->carrying)
    {
        alien->y -= round(speed * 1.25);
        if (offscreen(alien->bmp, alien->x, alien->y))
        {
            kill_alien(alien);
        }
    }
    else if (item)
    {
        //its pincers are at the bottom of the picture
        across = item->x + bitmap_width(item->bmp)/2 - (alien->x + bitmap_width(alien->bmp)/2);
        down = item->y + bitmap_height(item->bmp)/2 - (alien->y + bitmap_height(alien->bmp) - 16);
        distance = hypot(across, down);
        if (distance < 16)
        {
            alien->carrying = true;
            alien->loot = item->kind;
            reset_item(item);
            play_sound_effect_named("steal");
        }
        else
        {
            alien->x += round(across / distance * speed);
            alien->y += round(down / distance * speed);
        }
    }
    else
    {
        across = alien->target_x - alien->x;
        down = alien->target_y - alien->y;
        distance = hypot(across, down);
        if (distance < 12)
        {
            choose_thief_target(alien, game);
        }
        else
        {
            //it swerves as it goes, so it isn't easy to shoot
            across = across / distance;
            down = down / distance;
            alien->x += round((across - down * sin(alien->frames * 0.12)) * speed * 0.7);
            alien->y += round((down + across * sin(alien->frames * 0.12)) * speed * 0.7);
        }
    }
}

void update_splitter(alien_data *alien, const player_data *player, int wave)
//it weaves down the screen in big swings, leaning towards the player
{
    int lean;

    if (!alien->alive)
    {
        if (ready_to_spawn(alien, wave))
        {
            alien->alive = true;
            alien->frames = 0;
            alien->x = rnd_upto(screen_width() - bitmap_width(alien->bmp));
            alien->y = -bitmap_height(alien->bmp);
            alien->dy = round(2 * alien_speed(wave));
            reset_timer(alien->alien_timer);
        }
        return;
    }

    alien->frames ++;
    lean = alien->x + bitmap_width(alien->bmp)/2 < player->x + bitmap_width(player->bmp)/2 ? 1 : -1;
    alien->x += lean + round(sin(alien->frames * 0.055) * 7);
    alien->y += alien->dy + round(sin(alien->frames * 0.09) * 2);
    if (alien->x < 0) alien->x = 0;
    if (alien->x > screen_width() - bitmap_width(alien->bmp)) alien->x = screen_width() - bitmap_width(alien->bmp);
    if (offscreen(alien->bmp, alien->x, alien->y))
    {
        kill_alien(alien);
    }
}

void split(const alien_data *alien, splinter splinters[])
//a splitter has been shot. Its three ships fly apart, then go for the player
{
    int i;
    int piece = 0;
    float degrees;

    for (i = 0; i < MAX_SPLINTERS && piece < 3; i++)
    {
        if (!splinters[i].active)
        {
            degrees = 90 + piece * 120; //the way each of them was already pointing
            splinters[i].active = true;
            splinters[i].heading = degrees;
            splinters[i].turn_frames = SPLINTER_TURN;
            splinters[i].dx = cos(degrees * DEGREES_TO_RADIANS) * 4;
            splinters[i].dy = sin(degrees * DEGREES_TO_RADIANS) * 4;
            splinters[i].x = alien->x + bitmap_width(alien->bmp)/2 + splinters[i].dx * 6;
            splinters[i].y = alien->y + bitmap_height(alien->bmp)/2 + splinters[i].dy * 6;
            piece ++;
        }
    }
}

void update_splinters(game_data *game)
//they turn to face the closest player as they drift apart, then go straight for where the player was. They don't turn again after that.
{
    int i;
    float aim, turn;
    splinter *piece;
    const player_data *player;

    for (i = 0; i < MAX_SPLINTERS; i++)
    {
        piece = &game->splinters[i];
        if (!piece->active)
        {
            continue;
        }

        if (piece->turn_frames > 0)
        {
            player = nearest_player(game, piece->x, piece->y);
            aim = atan2(player->y + bitmap_height(player->bmp)/2 - piece->y, player->x + bitmap_width(player->bmp)/2 - piece->x) / DEGREES_TO_RADIANS;
            turn = fmod(aim - piece->heading, 360); //whichever way is shorter
            if (turn > 180) turn -= 360;
            if (turn < -180) turn += 360;
            piece->heading += turn / piece->turn_frames; //so it's facing exactly the right way when it goes
            piece->dx *= 0.93;
            piece->dy *= 0.93;
            piece->turn_frames --;
            if (piece->turn_frames == 0)
            {
                piece->dx = cos(piece->heading * DEGREES_TO_RADIANS) * SPLINTER_SPEED * alien_speed(game->wave);
                piece->dy = sin(piece->heading * DEGREES_TO_RADIANS) * SPLINTER_SPEED * alien_speed(game->wave);
            }
        }

        piece->x += piece->dx;
        piece->y += piece->dy;
        if (piece->x < -30 || piece->x > screen_width() + 30 || piece->y < -30 || piece->y > screen_height() + 30)
        {
            piece->active = false;
        }
    }
}

int most_of_kind(alien_kind kind, int in_play, bool all_introduced)
//how many of a kind can be on the screen at once. Shooters and stalkers stay until they're shot, so without a limit they'd
//slowly take over from the ones that leave by themselves. Once every kind has turned up, there are fewer of each.
{
    switch (kind)
    {
        case shooter: return ceil(in_play / (all_introduced ? 8.0 : 3.0));
        case stalker: return ceil(in_play / (all_introduced ? 6.0 : 3.0));
        case splitter: return ceil(in_play / 14.0);
        default: return in_play;
    }
}

alien_kind choose_alien_kind(game_data *game)
//what should turn up next? The first time a kind can, it does. After that it's a mix of everything the player has met.
{
    int i;
    int in_play = 1;
    int alive[splitter + 1] = {0};
    int seconds = game_seconds(game);
    alien_kind kind;

    for (kind = shooter; kind <= splitter; kind++)
    {
        if (!game->introduced[kind] && seconds >= kind_time(kind) && !(kind == thief && game->fight == 0))
        {
            game->introduced[kind] = true;
            return kind;
        }
    }

    for (i = 0; i < MAX_ALIENS; i++)
    {
        if (game->aliens[i].seen) in_play ++;
        if (game->aliens[i].alive) alive[game->aliens[i].kind] ++;
    }

    if (game->introduced[thief] && game->thief_frames == 0 && alive[thief] < (game->wave >= THIRD_THIEF_WAVE ? 3 : 2) + game->player_count - 1)
    {
        game->thief_frames = THIEF_GAP;
        return thief;
    }

    kind = (alien_kind) rnd_upto(splitter + 1);
    if (kind == thief || !game->introduced[kind] || alive[kind] >= most_of_kind(kind, in_play, game->introduced[splitter]))
    {
        return charger;
    }
    return kind;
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

void start_boss_fight(game_data *game)
//sound the alarm, clear the screen of aliens, and stop the clocks so that the waves carry on from here after the fight
{
    int i;

    switch (game->fight)
    {
        case eye_fight:
            setup_eye(&game->boss, game);
        break;
        case worm_fight:
            setup_worm(&game->boss, game);
        break;
        case both_fight:
            setup_eye(&game->boss, game);
            setup_worm(&game->partner, game);
            game->partner.state = boss_warning;
            game->partner.frames = 0;
        break;
        default:
            setup_queen(&game->boss, game);
        break;
    }

    game->boss.state = boss_warning;
    game->boss.frames = 0;
    game->boss.reward = game->boss.kind == queen_boss ? QUEEN_REWARD : BOSS_REWARD * (game->fight + 1);
    game->fight ++;
    pause_timer(game->game_time);

    for (i = 0; i < MAX_ALIENS; i++)
    {
        pause_timer(game->aliens[i].alien_timer);
        game->aliens[i].leaving = true;
    }

    play_sound_effect_named("alarm");
}

void end_boss_fight(game_data *game)
//bring the normal aliens back
{
    int i;

    game->boss.state = boss_beaten;
    game->boss.frames = 0;
    resume_timer(game->game_time);

    for (i = 0; i < MAX_ALIENS; i++)
    {
        resume_timer(game->aliens[i].alien_timer);
        game->aliens[i].leaving = false;
    }
}

void drop_power_ups(game_data *game)
//the boss is dead: hand out the points and a shield, and let the power-ups each player doesn't have yet float out of it. Everything else waits for them to choose.
{
    int i, kind;
    boss_data *boss = &game->boss;
    power_up *choice;

    boss->state = boss_reward;
    boss->frames = 0;
    boss->choice_frames = 0;
    game->score += boss->reward;
    play_sound_effect_named("shield_active");

    for (i = 0; i < game->player_count; i++)
    {
        boss->choice_count[i] = 0;
        boss->hovered[i] = -1;
        boss->picked[i] = no_power;
        boss->chosen[i] = false;
        if (game->players[i].alive)
        {
            game->players[i].shield += 1;
        }

        for (kind = rapid_fire; kind <= bomb_factory && boss->kind != queen_boss; kind++)
        {
            if (!game->players[i].powers[kind])
            {
                choice = &boss->choices[i][boss->choice_count[i]];
                choice->kind = (power_kind) kind;
                choice->x = boss->x;
                choice->y = boss->y;
                boss->choice_count[i] ++;
            }
        }
        if (boss->choice_count[i] == 0)
        {
            boss->chosen[i] = true; //they already have them all, so there's nothing to wait for
        }
    }

    if (boss->kind == queen_boss)
    {
        game->crowned = true;
        play_sound_effect_named("victory");
    }
}

bool any_power(const player_data *player)
//has the player beaten a boss?
{
    return player->powers[rapid_fire] || player->powers[auto_shield] || player->powers[bomb_factory];
}

int bomb_drop(const player_data *player)
//how many bombs a bomb pickup is worth. Doubled after the first boss
{
    return any_power(player) ? 2 : 1;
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

void take_power_up(game_data *game, player_data *player, power_kind kind)
//the player keeps this one until the game's over, and gets some use out of it straight away.
{
    player->powers[kind] = true;
    player->fire_blocked = true;
    game->boss.picked[player->number] = kind;
    game->boss.chosen[player->number] = true;

    if (!player->alive) //their mate beat the boss without them. They still get it, but it only starts working once they're back
    {
        return;
    }

    switch (kind)
    {
        case rapid_fire:
            player->ammo += RAPID_FIRE_AMMO_DROP;
        break;
        case auto_shield:
            player->shield += 1;
        break;
        case bomb_factory:
            player->bombs += bomb_drop(player);
        break;
        default:
        break;
    }

    play_sound_effect_named("laser_recharge");
}

void update_choices(game_data *game)
//move the power-ups into place, then let each player take the one they're on by pressing fire. Then the normal aliens come back.
{
    int i, n;
    bitmap bmp;
    power_up *choice;
    player_data *player;
    boss_data *boss = &game->boss;
    bool had_choices = false;
    bool anyone_chosen = false;
    bool all_chosen = true;

    for (n = 0; n < game->player_count; n++)
    {
        if (boss->choice_count[n] > 0) had_choices = true;
        if (boss->choice_count[n] > 0 && boss->chosen[n]) anyone_chosen = true;
    }
    if (anyone_chosen)
    {
        boss->choice_frames ++;
    }

    for (n = 0; n < game->player_count; n++)
    {
        player = &game->players[n];
        boss->hovered[n] = -1;

        for (i = 0; i < boss->choice_count[n]; i++)
        {
            choice = &boss->choices[n][i];
            bmp = power_bitmap(choice->kind);

            choice->x += (screen_width()/2 + (i - (boss->choice_count[n] - 1) / 2.0) * 220 - choice->x) * 0.12;
            choice->y += (280 - choice->y) * 0.12;

            if (boss->frames > POWER_FLY_FRAMES && bitmap_collision(player->bmp, player->x, player->y, bmp, choice->x - bitmap_width(bmp)/2, choice->y - bitmap_height(bmp)/2))
            {
                boss->hovered[n] = i;
            }
        }

        if (!boss->chosen[n])
        {
            if (player->alive && boss->hovered[n] >= 0 && player->fire_pressed)
            {
                take_power_up(game, player, boss->choices[n][boss->hovered[n]].kind);
            }
            else if (!player->alive || boss->choice_frames > CHOICE_FRAMES) //they can't choose, or they're taking forever
            {
                take_power_up(game, player, boss->choices[n][0].kind);
            }
        }
        if (!boss->chosen[n])
        {
            all_chosen = false;
        }
    }

    if (all_chosen && (had_choices || boss->frames > (boss->kind == queen_boss ? VICTORY_FRAMES : 110)))
    {
        end_boss_fight(game);
    }
}

void update_powers(player_data *player)
//auto-shield makes a new shield when there's none left, and the bomb factory never stops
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

    if (player->powers[bomb_factory])
    {
        player->bomb_frames ++;
        if (player->bomb_frames >= BOMB_FACTORY_FRAMES)
        {
            player->bomb_frames = 0;
            player->bombs += 1;
            play_sound_effect_named("laser_recharge");
        }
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

void next_queen_stage(boss_data *boss)
//when everything in this stage has been destroyed, it's on to the next
{
    int i;
    queen_data *queen = &boss->queen;
    int first = queen->stage == queen_sacs ? 0 : QUEEN_SACS;
    int last = queen->stage == queen_sacs ? QUEEN_SACS : QUEEN_HEART;

    if (queen->stage == queen_heart)
    {
        return;
    }
    for (i = first; i < last; i++)
    {
        if (queen->health[i] > 0)
        {
            return;
        }
    }
    queen->stage ++;
    queen->stage_frames = 0;
    queen->hatching = -1;
    queen->hatch_frames = 90;
    play_sound_effect_named("roar");
}

void fire_queen_shots(boss_data *boss, const player_data *player)
{
    int i;
    queen_data *queen = &boss->queen;
    int f = queen->stage_frames;
    int middle_y = boss->y + QUEEN_PART_Y[QUEEN_HEART] + 40;
    float speed = 3.6;
    float aim = atan2(player->y + 44 - middle_y, player->x + 43 - boss->x) / DEGREES_TO_RADIANS;
    float gun_x, gun_y;
    int attack;
    int rest = queen->health[QUEEN_HEART] < queen->heart_health/2 ? HEART_SHORT_REST : HEART_REST;

    switch (queen->stage)
    {
        case queen_sacs: //she spits, but the sacs are doing most of the work
            if (f % 110 == 80)
            {
                for (i = -1; i <= 1; i++)
                {
                    fire_boss_shot(boss, boss->x, middle_y, aim + i * 18, speed);
                }
            }
        break;

        case queen_guns:
            if (f < 60) //they're still opening
            {
                break;
            }
            for (i = QUEEN_SACS; i < QUEEN_HEART; i++)
            {
                gun_x = boss->x + QUEEN_PART_X[i];
                gun_y = boss->y + QUEEN_PART_Y[i] + 26;
                if (queen->health[i] <= 0)
                {
                    continue;
                }
                if (f / 260 % 2 == 0) //they take turns to aim a burst at the player...
                {
                    if (f / 40 % QUEEN_GUNS == i - QUEEN_SACS && f % 40 < 24 && f % 8 == 0)
                    {
                        fire_boss_shot(boss, gun_x, gun_y, atan2(player->y + 44 - gun_y, player->x + 43 - gun_x) / DEGREES_TO_RADIANS, speed + 1);
                    }
                }
                else if ((f + i * 5) % 20 == 0) //...or all sweep from side to side
                {
                    fire_boss_shot(boss, gun_x, gun_y, 90 + sin(f * 0.025 + i) * 48, speed);
                }
            }
        break;

        case queen_heart:
            if (f < 70) //her ribs are still opening
            {
                break;
            }
            attack = f / (HEART_ATTACK + rest) % 3;
            if (f % (HEART_ATTACK + rest) >= HEART_ATTACK)
            {
                break;
            }
            if (attack == 0 && f % 11 == 0) //a spiral
            {
                boss->angle += 23;
                for (i = 0; i < 3; i++)
                {
                    fire_boss_shot(boss, boss->x, middle_y - 30, boss->angle + i * 120, speed);
                }
            }
            else if (attack == 1 && f % 55 == 0) //rings
            {
                boss->angle = rnd_upto(360);
                for (i = 0; i < 16; i++)
                {
                    fire_boss_shot(boss, boss->x, middle_y - 30, boss->angle + i * 22.5, speed - 0.4);
                }
            }
            else if (attack == 2 && f % 42 == 0) //a spread at the player
            {
                for (i = -2; i <= 2; i++)
                {
                    fire_boss_shot(boss, boss->x, middle_y - 30, aim + i * 16, speed + 0.6);
                }
            }
        break;
    }
}

void update_queen(boss_data *boss, const player_data *player)
//she comes down from the top, then sways from side to side
{
    int i;
    queen_data *queen = &boss->queen;
    float edge = (screen_width() - bitmap_width(bitmap_named("queen"))) / 2 + 10; //how far she can go from the middle
    float speed = queen->stage == queen_heart ? 1.6 : 0.7;

    for (i = 0; i < QUEEN_PARTS; i++)
    {
        if (queen->hurt_frames[i] > 0) queen->hurt_frames[i] --;
    }

    if (boss->state == boss_arriving)
    {
        if (boss->frames == 1)
        {
            play_sound_effect_named("roar");
        }
        if (boss->frames % 2 == 0)
        {
            boss->y += 3;
        }
        if (boss->y >= QUEEN_Y)
        {
            boss->state = boss_fighting;
            boss->frames = 0;
        }
        return;
    }

    queen->stage_frames ++;
    queen->x += boss->dx * speed;
    if (queen->x < screen_width()/2 - edge) boss->dx = 1;
    if (queen->x > screen_width()/2 + edge) boss->dx = -1;
    boss->x = round(queen->x);
    boss->y = QUEEN_Y + round(sin(boss->frames * (queen->stage == queen_heart ? 0.06 : 0.025)) * 6);

    if (queen->stage == queen_heart && queen->ribs < 36)
    {
        queen->ribs += 0.8;
    }
    fire_queen_shots(boss, player);
}

void hatch(game_data *game, float x, float y, alien_kind kind)
//one of the normal aliens comes out of the queen
{
    int i;
    float speed = alien_speed(game->wave);
    alien_data *alien;

    for (i = 0; i < MAX_ALIENS; i++)
    {
        alien = &game->aliens[i];
        if (!alien->alive && alien->leaving && alien->spawn_time <= LONGEST_RESPAWN) //the rest are waiting for their first wave
        {
            alien->kind = kind;
            alien->bmp = alien_bitmap(kind);
            alien->alive = true;
            alien->leaving = false;
            alien->seen = true;
            alien->carrying = false;
            alien->frames = 0;
            alien->x = x - bitmap_width(alien->bmp)/2;
            alien->y = y - bitmap_height(alien->bmp)/2;
            alien->dx = round((rnd_upto(3) + 1) * speed);
            alien->dy = kind == charger ? round((rnd_upto(5) + 5) * speed) : kind == splitter ? round(2 * speed) : alien->dx;
            choose_thief_target(alien, game); //only a thief uses it
            resume_timer(alien->alien_timer);
            reset_timer(alien->alien_timer);
            play_sound_effect_named("hatch");
            break;
        }
    }
}

void update_hatching(game_data *game)
//her sacs take turns to swell up and hatch. Once she's down to her heart, chargers come out of what's left of them.
{
    int i, roll;
    int out = 0;
    int thieves = 0;
    queen_data *queen = &game->boss.queen;

    for (i = 0; i < MAX_ALIENS; i++)
    {
        if (game->aliens[i].alive)
        {
            out ++;
            if (game->aliens[i].kind == thief) thieves ++;
        }
    }

    if (queen->stage == queen_guns)
    {
        return;
    }
    if (queen->hatching < 0)
    {
        queen->hatch_frames --;
        if (queen->hatch_frames <= 0 && out < MOST_HATCHED + (game->player_count - 1) * COOP_HATCHED)
        {
            i = rnd_upto(QUEEN_SACS);
            if (queen->stage == queen_heart)
            {
                hatch(game, game->boss.x + QUEEN_PART_X[i], game->boss.y + QUEEN_PART_Y[i], charger);
                queen->hatch_frames = 110;
            }
            else if (queen->health[i] > 0) //if this one's gone, try again next frame
            {
                queen->hatching = i;
                queen->hatch_frames = 0;
            }
        }
        return;
    }

    queen->hatch_frames ++;
    if (queen->hatch_frames >= HATCH_FRAMES)
    {
        i = queen->hatching;
        roll = rnd_upto(100);
        hatch(game, game->boss.x + QUEEN_PART_X[i], game->boss.y + QUEEN_PART_Y[i] + 20,
            roll < 40 ? charger : roll < 68 ? stalker : roll < 84 || thieves >= 2 ? splitter : thief);
        queen->hatching = -1;
        queen->hatch_frames = 50;
    }
}

void kill_the_brood(game_data *game)
//when the queen dies, so does everything that came out of her
{
    int i;

    for (i = 0; i < MAX_ALIENS; i++)
    {
        if (game->aliens[i].alive && !game->aliens[i].leaving)
        {
            add_blast(&game->boss, game->aliens[i].x + 35, game->aliens[i].y + 45);
            kill_alien(&game->aliens[i]);
        }
    }
    for (i = 0; i < MAX_SPLINTERS; i++)
    {
        if (game->splinters[i].active)
        {
            add_blast(&game->boss, game->splinters[i].x, game->splinters[i].y);
            game->splinters[i].active = false;
        }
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
    for (i = 0; i < PLAYERS; i++)
    {
        if (boss->touch_frames[i] > 0) boss->touch_frames[i] --;
    }

    for (i = 0; i < MAX_BLASTS; i++)
    {
        if (boss->blasts[i].frames > 0) boss->blasts[i].frames --;
    }

    if (boss->kind == worm_boss && boss_is_attacking(boss))
    {
        update_worm(boss, player);
    }
    else if (boss->kind == queen_boss && boss_is_attacking(boss))
    {
        update_queen(boss, player);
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
            if (boss->frames > (boss->kind == queen_boss ? QUEEN_DYING_FRAMES : BOSS_DYING_FRAMES))
            {
                boss->state = boss_gone;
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

void update_aliens(alien_data *alien, game_data *game)
//depending on what kind of alien is passed in, call the relevant procedure for that alien to update it.
{
    int i;
    const player_data *target = nearest_player(game, alien->x, alien->y);

    if (!alien->alive && ready_to_spawn(alien, game->wave)) //it's about to turn up, and it could be anything
    {
        alien->kind = choose_alien_kind(game);
        alien->bmp = alien_bitmap(alien->kind);
        alien->seen = true;
    }

    switch (alien->kind)
    {
        case shooter:
            update_shooter(alien, game->wave);
        break;
        case charger: 
            update_charger(alien, game->wave);
        break;
        case stalker:
            update_stalker(alien, target, game->wave);
        break;
        case thief:
            update_thief(alien, game);
        break;
        case splitter:
            update_splitter(alien, target, game->wave);
        break;
    }

    //a shooter's bullets keep flying after it has been killed, even if something else has turned up in its place
    for (i = 0; i < MAX_BULLETS; i++)
    {
        update_bullet(&alien->alien_bullet[i], false);
    }
}

void place_boss_fight_item(item_data *item)
//during the boss fight, pickups drift across below the boss where the player can reach them
{
    item->x = 100 + rnd_upto(screen_width() - 200);
    item->y = screen_height()/2 + 40 + rnd_upto(200);
    item->dx = item->x < screen_width()/2 ? 1 : -1;
    item->dy = 0;
}

void update_items(item_data *item, const game_data *game, const player_data *owner)
//If i decide to add more than 2 powerups, use case statement instead of if.
//owner is the player whose share it is. Anyone can take it, but while they're dead all they get is revives, so that whoever's left doesn't have twice as many pickups to themselves.
{
    bool boss_fight = boss_is_attacking(&game->boss) || boss_is_attacking(&game->partner);
    int seconds = item->spawn_time;

    if (boss_fight) seconds = BOSS_ITEM_TIME;
    else if (game->introduced[thief]) seconds = game->player_count > 1 ? COOP_THIEF_ITEM_GAP : THIEF_ITEM_GAP;
    else if (game->player_count > 1 && seconds > COOP_ITEM_GAP) seconds = COOP_ITEM_GAP;

    if(!item->active)
    {
        if (timer_ticks(item->item_timer)/1000 > seconds)
        {
            item->kind = choose_item_kind(game, boss_fight);
            if (!owner->alive && item->kind != revive)
            {
                reset_item(item);
                return;
            }
            item->active = true;
            item->bmp = item_bitmap(item->kind);
            reset_timer(item->item_timer);
            if (boss_fight)
            {
                place_boss_fight_item(item);
                return;
            }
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
        }
    }
    else
    {  
        item->x += item->dx;
        item->y += item->dy;
        if( offscreen(item->bmp, item->x, item->y) )
        {
            reset_item(item);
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


void hurt_player(player_data *player)
//only kill the player if the shield isn't active, otherwise just deactivate the shield.
{
    if (player->safe_frames > 0)
    {
        return;
    }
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

void check_alien_collision(game_data *game, int number, player_data *player)
//
// Check collisions between an alien, a player and bullets
//
{
    int i;
    alien_data *alien = &game->aliens[number];
    const alien_data *shown = &seen_by(game, player)->aliens[number]; //where it was on this player's screen

    if (player->alive && alien->alive && !alien->leaving && shown->alive && alien_hit_player(shown, player))
    {
        hurt_player(player);
        alien->alive = false;
    }

    for(i = 0; i < MAX_BULLETS; i++)
    {
        if(alien->alive && bullet_hit_alien(alien, &player->player_bullet[i]))
        {
        	play_sound_effect_named("explosion");
            if (alien->kind == splitter) split(alien, game->splinters);
            kill_alien(alien);
        	game->score += 50;
        	player->player_bullet[i].active = false;

        }
        
        //only shooters fire, but the bullets can outlive the one that fired them
        if(player->alive && alien->alien_bullet[i].active && bullet_hit_player(player, &shown->alien_bullet[i]))
        {
            if(player->shield > 0)
            {
                game->score += 50;
            }
            hurt_player(player);
            alien->alien_bullet[i].active = false;
        }   
    }
}

void check_bomb_collision(game_data *game, alien_data *alien, bomb_data *bomb)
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
            if (alien->kind == splitter) split(alien, game->splinters);
            kill_alien(alien);
            game->score += 50;
            bomb->shots[i].active = false;
        }
    }
}

void check_player_shots(game_data *game, player_data *player)
//
// A player's own bullets hurt them if they bounce back, and everything their mate fires hurts them too
//
{
    int i, n;
    bool own;
    bullet *shot;
    const game_data *seen = seen_by(game, player);

    if (!player->alive || player->safe_frames > 0)
    {
        return;
    }

    for (n = 0; n < game->player_count; n++)
    {
        own = n == player->number;
        for (i = 0; i < MAX_BULLETS; i++)
        {
            shot = &game->players[n].player_bullet[i];
            if (player->alive && shot->active && (has_bounced(shot) || (!own && game->boss.state != boss_reward)) && bullet_hit_player(player, &seen->players[n].player_bullet[i]))
            {
                shot->active = false;
                if (own || player->friendly_frames == 0)
                {
                    hurt_player(player);
                    if (!own) player->friendly_frames = FRIENDLY_FRAMES;
                }
            }
        }

        for (i = 0; i < MAX_BOMB_SHOTS && !own; i++)
        {
            shot = &game->bombs[n].shots[i];
            if (player->alive && shot->active && bullet_hit_player(player, &seen->bombs[n].shots[i]))
            {
                shot->active = false;
                if (player->friendly_frames == 0) //one bomb only counts once
                {
                    hurt_player(player);
                    player->friendly_frames = FRIENDLY_FRAMES;
                }
            }
        }
    }
}

void check_crash(game_data *game)
//
// If the players fly into each other, it hurts both of them
//
{
    player_data *a = &game->players[0];
    player_data *b = &game->players[1];

    if (game->crash_frames > 0)
    {
        game->crash_frames --;
    }
    else if (a->alive && b->alive && a->safe_frames == 0 && b->safe_frames == 0 && game->boss.state != boss_reward
        && bitmap_collision(a->bmp, a->x, a->y, b->bmp, b->x, b->y))
    {
        hurt_player(a);
        hurt_player(b);
        game->crash_frames = CRASH_FRAMES;
    }
}

void update_wreck(player_data *player)
//it drifts around the screen, bouncing off the edges, until someone brings it back
{
    player->wreck_x += player->wreck_dx;
    player->wreck_y += player->wreck_dy;
    player->wreck_angle += 1.2;
    player->down_frames ++;
    if ((player->wreck_x < 45 && player->wreck_dx < 0) || (player->wreck_x > screen_width() - 45 && player->wreck_dx > 0))
    {
        player->wreck_dx = -player->wreck_dx;
    }
    if ((player->wreck_y < 45 && player->wreck_dy < 0) || (player->wreck_y > screen_height() - 45 && player->wreck_dy > 0))
    {
        player->wreck_dy = -player->wreck_dy;
    }
}

void check_revive(game_data *game, player_data *player)
//
// A player with a revive brings their mate back by touching the wreck. Their mate keeps their power-ups, but has to start collecting everything else again.
//
{
    player_data *mate = &game->players[1 - player->number];
    const player_data *shown = &seen_by(game, player)->players[mate->number];
    bitmap wreck = wreck_bitmap(mate);

    if (player->alive && player->has_revive && mate->here && !mate->alive
        && bitmap_collision(player->bmp, player->x, player->y, wreck, shown->wreck_x - bitmap_width(wreck)/2, shown->wreck_y - bitmap_height(wreck)/2))
    {
        player->has_revive = false;
        mate->alive = true;
        mate->safe_frames = SAFE_FRAMES;
        mate->shield = REVIVED_SHIELDS;
        mate->shield_frames = 0;
        mate->bombs = 0;
        mate->bomb_frames = 0;
        mate->ammo = ammo_drop(mate);
        mate->x = round(mate->wreck_x) - bitmap_width(mate->bmp)/2; //only until they move
        mate->y = round(mate->wreck_y) - bitmap_height(mate->bmp)/2;
        play_sound_effect_named("revive");
    }
}

bool shoot_splinter(splinter *piece, bitmap bmp, bullet shots[], int count)
//has one of these shots hit it? If so, that's the end of both of them
{
    int i;

    for (i = 0; i < count; i++)
    {
        if (shots[i].active && bitmap_collision(bmp, piece->x - bitmap_width(bmp)/2, piece->y - bitmap_height(bmp)/2, shots[i].bmp, shots[i].x, shots[i].y))
        {
            shots[i].active = false;
            piece->active = false;
            return true;
        }
    }
    return false;
}

void check_splinter_collisions(game_data *game)
//
// Check collisions between what's left of the splitters, the players and their shots
//
{
    int i, n;
    bitmap bmp;
    player_data *player;
    const splinter *shown;

    for (i = 0; i < MAX_SPLINTERS; i++)
    {
        for (n = 0; n < game->player_count && game->splinters[i].active; n++)
        {
            player = &game->players[n];
            bmp = splinter_bitmap(&game->splinters[i]);
            if (shoot_splinter(&game->splinters[i], bmp, player->player_bullet, MAX_BULLETS) || shoot_splinter(&game->splinters[i], bmp, game->bombs[n].shots, MAX_BOMB_SHOTS))
            {
                play_sound_effect_named("explosion");
                game->score += 25;
                break;
            }

            shown = &seen_by(game, player)->splinters[i];
            bmp = splinter_bitmap(shown);
            if (player->alive && shown->active && bitmap_collision(bmp, shown->x - bitmap_width(bmp)/2, shown->y - bitmap_height(bmp)/2, player->bmp, player->x, player->y))
            {
                game->splinters[i].active = false;
                hurt_player(player);
            }
        }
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

void play_hit_sound(const boss_data *boss)
//the eye is metal, and the worm and the queen aren't. There are three of each, so that it doesn't get repetitive.
{
    static const char *metal[] = {"hit_metal1", "hit_metal2", "hit_metal3"};
    static const char *flesh[] = {"hit_flesh1", "hit_flesh2", "hit_flesh3"};

    play_sound_effect_named((boss->kind == eye_boss ? metal : flesh)[rnd_upto(3)]);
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
            play_hit_sound(boss);

            if (boss->health == boss->most_health/2) //boss_is_angry() from here on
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
            && !(can_bounce && has_bounced(&shots[i]))
            && worm_touches(worm, shots[i].bmp, shots[i].x, shots[i].y, &piece))
        {
            if (piece >= 0)
            {
                shots[i].active = false;
                boss->health --;
                worm->pieces[piece].health --;
                worm->pieces[piece].hurt_frames = 4;
                play_hit_sound(boss);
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
                play_hit_sound(boss);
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

bool queen_part_open(const queen_data *queen, int part)
//can this part be hurt now?
{
    if (queen->health[part] <= 0)
    {
        return false;
    }
    switch (queen->stage)
    {
        case queen_sacs: return part < QUEEN_SACS;
        case queen_guns: return part >= QUEEN_SACS && part < QUEEN_HEART && queen->stage_frames >= 30;
        default: return part == QUEEN_HEART && queen->stage_frames >= 40;
    }
}

bool queen_touches(const boss_data *boss, bitmap bmp, int x, int y)
{
    int i;
    bitmap body = bitmap_named("queen");
    bitmap sac = bitmap_named("queen_sac");

    if (bitmap_collision(body, boss->x - bitmap_width(body)/2, boss->y - bitmap_height(body)/2, bmp, x, y))
    {
        return true;
    }
    for (i = 0; i < QUEEN_SACS; i++)
    {
        if (boss->queen.health[i] > 0 && bitmap_collision(sac, boss->x + QUEEN_PART_X[i] - bitmap_width(sac)/2, boss->y + QUEEN_PART_Y[i] - bitmap_height(sac)/2, bmp, x, y))
        {
            return true;
        }
    }
    return false;
}

void hit_queen(boss_data *boss, bullet shots[], int count, bool can_bounce)
//
// Shots only hurt the parts that are open. Everywhere else is armour: bullets bounce off it, and a bomb's shots do nothing.
//
{
    int i, part, x, y;
    queen_data *queen = &boss->queen;

    for (i = 0; i < count; i++)
    {
        if (!shots[i].active || boss->health <= 0 || (can_bounce && has_bounced(&shots[i])))
        {
            continue;
        }
        x = shots[i].x + bitmap_width(shots[i].bmp)/2 - boss->x;
        y = shots[i].y + bitmap_height(shots[i].bmp)/2 - boss->y;

        for (part = 0; part < QUEEN_PARTS; part++)
        {
            if (boss->state == boss_fighting && queen_part_open(queen, part)
                && abs(x - QUEEN_PART_X[part]) < QUEEN_PART_SIZE[part] && abs(y - QUEEN_PART_Y[part]) < QUEEN_PART_SIZE[part] + 34) //enough to count before it touches the armour underneath
            {
                shots[i].active = false;
                boss->health --;
                queen->health[part] --;
                queen->hurt_frames[part] = 4;
                play_hit_sound(boss);
                if (queen->health[part] <= 0)
                {
                    add_blast(boss, boss->x + QUEEN_PART_X[part], boss->y + QUEEN_PART_Y[part]);
                    play_sound_effect_named("explosion");
                    if (queen->hatching == part)
                    {
                        queen->hatching = -1;
                        queen->hatch_frames = 50;
                    }
                    next_queen_stage(boss);
                }
                break;
            }
        }

        if (shots[i].active && queen_touches(boss, shots[i].bmp, shots[i].x, shots[i].y))
        {
            if (can_bounce)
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

bool boss_touches_player(const boss_data *boss, const player_data *player)
{
    int piece;

    switch (boss->kind)
    {
        case worm_boss: return worm_touches(&boss->worm, player->bmp, player->x, player->y, &piece);
        case queen_boss: return queen_touches(boss, player->bmp, player->x, player->y);
        default: return boss_touches(boss, player->bmp, player->x, player->y);
    }
}

void check_boss_collision(game_data *game, bool partner)
//
// Check collisions between a boss, its shots, the players and their shots
//
{
    int i, n;
    bitmap shot = bitmap_named("boss_shot"); //the others' shots are the same size and shape
    boss_data *boss = partner ? &game->partner : &game->boss;
    const boss_data *shown;
    player_data *player;

    if (boss_is_attacking(boss))
    {
        for (n = 0; n < game->player_count; n++)
        {
            player = &game->players[n];
            if (boss->kind == worm_boss)
            {
                hit_worm(boss, player->player_bullet, MAX_BULLETS, true);
                hit_worm(boss, game->bombs[n].shots, MAX_BOMB_SHOTS, false);
            }
            else if (boss->kind == queen_boss)
            {
                hit_queen(boss, player->player_bullet, MAX_BULLETS, true);
                hit_queen(boss, game->bombs[n].shots, MAX_BOMB_SHOTS, false);
            }
            else
            {
                hit_boss(boss, player->player_bullet, MAX_BULLETS);
                hit_boss(boss, game->bombs[n].shots, MAX_BOMB_SHOTS);
            }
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
    }

    for (n = 0; n < game->player_count; n++)
    {
        player = &game->players[n];
        shown = partner ? &seen_by(game, player)->partner : &seen_by(game, player)->boss; //where it was on this player's screen

        if (player->alive && boss_is_attacking(boss) && boss_is_attacking(shown) && boss->touch_frames[n] == 0 && boss_touches_player(shown, player))
        {
            hurt_player(player);
            boss->touch_frames[n] = 60; //a second to get away before it hurts again
        }

        for (i = 0; i < MAX_BOSS_SHOTS; i++)
        {
            if (player->alive && boss->shots[i].active && shown->shots[i].active
                && bitmap_collision(player->bmp, player->x, player->y, shot, shown->shots[i].x - bitmap_width(shot)/2, shown->shots[i].y - bitmap_height(shot)/2))
            {
                boss->shots[i].active = false;
                hurt_player(player);
            }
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

void check_item_collision(game_data *game, int number, player_data *player)
//
// Check collisions between an item and a player
//
{
    item_data *item = &game->items[number];

    if (player->alive && item->active && item_hit_player(player, &seen_by(game, player)->items[number]))
    {
        switch (item->kind)
        {
            case ammo: 
                player->ammo += ammo_drop(player);
                play_sound_effect_named("laser_recharge");
            break;
            case shield: 
                player->shield += 1;
                play_sound_effect_named("shield_active");
            break;
            case bomb:
                player->bombs += bomb_drop(player);
                play_sound_effect_named("laser_recharge");
            break;
            case revive:
                player->has_revive = true;
                play_sound_effect_named("shield_active");
            break;
        }
        game->score += 50;
        reset_item(item);
    }

}

void update_game(game_data *game)
//update all of the game data
{
    int i, n;
    int seconds = game_seconds(game);
    player_data *player;

    game->frame ++;
    for (n = 0; n < game->player_count; n++)
    {
        update_player(&game->players[n]);
        update_bomb(&game->bombs[n]);
    }

    for (i = 0; i < MAX_ALIENS; i++)
    {
        for (n = 0; n < game->player_count; n++)
        {
            check_alien_collision(game, i, &game->players[n]);
            check_bomb_collision(game, &game->aliens[i], &game->bombs[n]);
        }
        if (!game->aliens[i].alive && !game->aliens[i].leaving && boss_is_here(&game->boss)) //one of the queen's, and it's dead, so it doesn't come back until she has gone
        {
            game->aliens[i].leaving = true;
            pause_timer(game->aliens[i].alien_timer);
        }
        if (game->aliens[i].leaving)
        {
            update_leaving_alien(&game->aliens[i]);
        }
        else
        {
            update_aliens(&game->aliens[i], game);
        }
       
    }

    if (game->thief_frames > 0 && !boss_is_here(&game->boss))
    {
        game->thief_frames --;
    }
    update_splinters(game);
    check_splinter_collisions(game);

    if (skip_first_boss && game->fight == 0 && seconds >= 1)
    {
        start_boss_fight(game);
        drop_power_ups(game);
    }
    else if (!boss_is_here(&game->boss) && game->fight < fight_count && seconds >= fight_time(game->fight))
    {
        start_boss_fight(game);
    }

    update_boss(&game->boss, boss_target(game, &game->boss));
    update_boss(&game->partner, boss_target(game, &game->partner));
    if (game->boss.kind == queen_boss && game->boss.state == boss_fighting)
    {
        update_hatching(game);
    }
    if (game->boss.kind == queen_boss && game->boss.state == boss_dying)
    {
        kill_the_brood(game);
    }
    check_boss_collision(game, false);
    check_boss_collision(game, true);

    for (n = 0; n < game->player_count; n++)
    {
        player = &game->players[n];
        check_player_shots(game, player);
        if (game->player_count > 1)
        {
            check_revive(game, player);
            if (!player->alive) update_wreck(player);
        }
        if (player->safe_frames > 0) player->safe_frames --;
        if (player->friendly_frames > 0) player->friendly_frames --;
    }
    if (game->player_count > 1)
    {
        check_crash(game);
    }

    //the fight's over once everything that turned up for it is dead
    if (game->boss.state == boss_gone && (game->partner.state == boss_gone || !boss_is_here(&game->partner)))
    {
        game->partner.state = boss_beaten;
        drop_power_ups(game);
    }

    if (game->boss.state == boss_reward)
    {
        update_choices(game);
        reset_timer(game->score_timer); //no points for hanging around here
    }
    for (n = 0; n < game->player_count; n++)
    {
        if (game->players[n].alive)
        {
            update_powers(&game->players[n]);
        }

        //nothing new drops while a player is choosing, for the same reason
        if (game->boss.state != boss_reward || game->items[n].active)
        {
            update_items(&game->items[n], game, &game->players[n]);
        }
        for (i = 0; i < game->player_count; i++)
        {
            check_item_collision(game, n, &game->players[i]);
        }
    }

    //increase score increment each second the player survives if a new wave is reached:
    //(the score timer has to pass more than SCORE_TIME_DELAY whole seconds, so points come every 2 seconds)
  

    if( seconds >= 120 && !(boss_is_here(&game->boss) && game->fight == 1))
    {
        game->wave = 4;
        if (seconds >= ENDLESS_TIME)
        {
            game->wave = 5 + (seconds - ENDLESS_TIME) / WAVE_TIME;
            if (game->fight == fight_count) //there are no more bosses, so it's up to the aliens now
            {
                game->wave = 5 + (fight_time(queen_fight) - ENDLESS_TIME) / WAVE_TIME + (seconds - fight_time(queen_fight)) / LAST_WAVE_TIME;
            }
        }
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += game->wave * 5;
            reset_timer(game->score_timer);
        }
    }
    else if( seconds >= 60)
    {
        game->wave = 3;
        if(timer_ticks(game->score_timer)/1000 > SCORE_TIME_DELAY)
        {
            game->score += 15;
            reset_timer(game->score_timer);
        }
    }
    else if( seconds >= 25)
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
    fprintf(file_ptr, a_score.crowned ? "%d *\n" : "%d\n", a_score.score); //the star is for killing the queen
}

void write_scores_to_file(high_score high_scores[], const char *file)
//does exactly that!
{

    FILE *file_ptr;
    int i;

    if ((file_ptr = fopen(file, "w")) == NULL)
    printf("File could not be opened");
    else

    for (i = 0; i < MAX_HIGH_SCORES; i++)
    {
        populate_file_scores(file_ptr, high_scores[i]);
    }

    fclose(file_ptr);

}

void update_high_scores(my_string name, int player_score, bool crowned, high_score high_scores[], int position, const char *file)
//move all existing scores down one spot from the position where the player's score will be inserted,
//then insert the players score into the table.
{
    int i;

    for(i = MAX_HIGH_SCORES -1; i > position; i--)
    {
        strncpy(high_scores[i].name.str, high_scores[i-1].name.str, 256);    
        high_scores[i].score = high_scores[i-1].score;
        high_scores[i].crowned = high_scores[i-1].crowned;
    
    }
    
    if (name.str[0] == '\0') //an empty line would muddle up the file
    {
        strcpy(name.str, "No name");
    }
    strncpy(high_scores[position].name.str, name.str, 256); //cannot assign directly to arrays of strings - need to use strncpy instead
    high_scores[position].score = player_score;
    high_scores[position].crowned = crowned;

    write_scores_to_file(high_scores, file);
}

void game_over(int player_score, bool crowned, high_score high_scores[], const char *file, bool team)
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
            
            draw_text(team ? "Team name: " : "Enter your name: ", ColorYellow, load_font("retro.ttf", 24), left_edge() + (team ? 330 : 250), 430);
            if(!reading_text() && !key_down(VK_RETURN))
            {
                start_reading_text(ColorYellow, 25, load_font("retro.ttf", 24), left_edge() + 470, 430);
              
            }
            text_read_as_ascii(name.str);
            if( key_down(VK_RETURN) )
            {
                new_high_score = false;
                update_high_scores(name, player_score, crowned, high_scores, position, file);
                if (team)
                {
                    coop_share_score(name.str, player_score, crowned);
                }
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

void populate_score(FILE *file_ptr, high_score *a_score, int ypos)
//poplulate a single score record in the array

{   
    int c;

    fscanf(file_ptr, " %255[^\n]%*c", a_score->name.str);
    fscanf(file_ptr, "%d", &a_score->score);
    a_score->crowned = false;
    do //scores saved before there was a queen don't have anything after them
    {
        c = fgetc(file_ptr);
        if (c == '*') a_score->crowned = true;
    } while (c != '\n' && c != EOF);
    a_score->name_xpos = 260;
    a_score->score_xpos = 500;
    a_score->ypos = ypos;
}

void read_scores_from_file(high_score scores[], const char *file)
//reads in the list of high scores from the data file
{

    int i;
    FILE *file_ptr;

    int score_ypos = 120;

    if ((file_ptr = fopen(file, "r")) == NULL)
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

void new_game(game_data *game, int players)
{
   bool coop = players > 1;

   setup_game(game, players);
   hide_mouse(); 
   if (coop)
   {
       coop_playing(true);
   }

   do
   //main game loop
    {
        if(living_players(game) > 0)
        {
            handle_input(game);
            update_game(game);
            if (living_players(game) == 0)
            {
                //the game waits here until the explosion sound has finished
                do
                {
                    delay(1000);
                } while (sound_effect_playing(sound_effect_named("explosion") ) );
            }
            draw_game(game, 0);
            refresh_screen();
            if (coop)
            {
                history[game->frame % HISTORY] = *game;
                coop_start_frame(game->frame);
                draw_game(game, 1);
                coop_send_frame();
            }
            refresh_screen_restrict_fps(60);
        }
        else if (coop)
        {
            coop_mirror(true);
            read_scores_from_file(game->coop_scores, "coop_scores.dat");
            game_over(game->score, game->crowned, game->coop_scores, "coop_scores.dat", true);
            coop_mirror(false);
        }
        else
        {
            game_over(game->score, game->crowned, game->high_scores, "high_scores.dat", false);
        }

    } while ( ! window_close_requested() && ! key_down(VK_ESCAPE) );

   if (coop)
   {
       coop_playing(false);
   }
}


void draw_score(high_score score)
{
    char strscore[50];

    if (score.crowned)
    {
        draw_bitmap_named("crown", left_edge() + score.name_xpos - 40, score.ypos);
    }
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

void display_high_scores(game_data *game)
{
//procedure to draw the table of high scores. There's another for teams of two.

    int i;
    bool teams = false;
    const char *title;

    read_scores_from_file(game->coop_scores, "coop_scores.dat"); //a mate's computer might have added one
    do
    {
        process_events();
        clear_screen_to(ColorBlack);
        draw_backdrop("background");
        show_mouse();

        if (mouse_clicked(LEFT_BUTTON))
        {
            teams = !teams;
        }
        title = teams ? "CO-OP SCORES" : "HIGH SCORES";

        draw_text_centred(title, ColorYellow, 60, screen_width()/2, 10);

        for(i = 0; i < MAX_HIGH_SCORES; i++)
        {
            draw_score(teams ? game->coop_scores[i] : game->high_scores[i]);
        }
        
        draw_text_centred(teams ? "Click for the solo scores" : "Click for the co-op scores", ColorYellow, 20, screen_width()/2, 522);
        draw_text_centred("Press Esc to return to the main menu.", ColorWhite, 20, screen_width()/2, 552);

        refresh_screen();

        if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
        //allow toggle of full screen with ALT + ENTER
        {
            toggle_full_screen();
        }

    } while ( ! window_close_requested() && ! key_down(VK_ESCAPE));       
}


bool menu_item(const char *text, int y)
//draw one of the choices on the main menu. Returns true if it's clicked.
{
    const color blue = 0xFF3F48CC;
    int half = strlen(text) * 12;
    int x = screen_width()/2;
    bool on = mouse_x() >= x - half && mouse_x() <= x + half && mouse_y() >= y + 4 && mouse_y() < y + 44;

    draw_text_centred(text, on ? ColorWhite : blue, 48, x, y);
    return menu_button_clicked(x - half, x + half, y + 4, y + 43);
}

int main()
{
    static game_data main_game_data;
    bool newgame_clicked, coop_clicked, highscore_clicked, quit_clicked = false;
    bool escape_held = false; //was escape already down? The press that ends a game is still down when the menu appears

    //open_audio();
    open_graphics_window("Space Wars 2.0", 800, 600);
    //toggle_full_screen();

    load_default_colors();
    load_resources();

    read_scores_from_file(main_game_data.high_scores, "high_scores.dat");
        
//main menu - loop displaying this screen until one of the menu items are selected
   do
   {
        process_events();
        clear_screen_to(ColorBlack);
        draw_backdrop("title");
        draw_text_centred("2.0", ColorRed, 72, screen_width()/2 - 10, 214); //the title in the picture is a touch left of centre
        draw_text_centred("Toggle full screen (recommended): ALT + ENTER", ColorGrey, 20, screen_width()/2, 560);
        newgame_clicked = menu_item("New game", 312);
        coop_clicked = menu_item("Co-op", 360);
        highscore_clicked = menu_item("High scores", 408);
        quit_clicked = menu_item("Quit", 456);
        refresh_screen();
        show_mouse();

        //escape goes back one step at a time: from the game to the menu, then from full screen to a window
        if(key_down(VK_ESCAPE) && !escape_held)
        {
            leave_full_screen();
        }

        if(newgame_clicked)
        {
            new_game(&main_game_data, 1);
        }

        if(coop_clicked)
        {
            coop_open_lobby();
        }
        if(coop_start_pressed())
        {
            new_game(&main_game_data, 2);
        }

        if(highscore_clicked)
        {
            display_high_scores(&main_game_data);
        }

        escape_held = key_down(VK_ESCAPE);
        
        if( ( key_down(VK_RALT) || key_down(VK_LALT) ) && key_down(VK_RETURN) )
        {
            toggle_full_screen();
        }
    
    }   while( !quit_clicked && !window_close_requested() );
    
    return 0;
}
