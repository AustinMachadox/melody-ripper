#include "Theory.h"

// The progression library. Roman numerals are measured from the major scale, so a
// natural-minor loop reads i bVII bVI. ":2" means two beats, ":8" two bars. No suffix is one bar.
namespace theory
{
enum { GR = 1, HH = 2, RB = 4, PO = 8, JZ = 16, GO = 32, BL = 64, RK = 128, EL = 256, LA = 512, CI = 1024, LF = 2048, CL = 4096, OD = 8192, GU = 16384 };

const juce::StringArray& collections()
{
    static const juce::StringArray c { "All-time greats", "Hip hop and trap", "R&B and soul", "Pop", "Jazz", "Gospel",
                                       "Blues", "Rock", "Electronic", "Latin and Afro", "Dark and cinematic",
                                       "Lo-fi and dreamy", "Classical", "Off the map", "Guitar and folk" };
    return c;
}

namespace
{
struct Row { const char* name; const char* roman; int scale; int tags; const char* note; };
constexpr int MA = 0, MI = 1, DO = 2, MX = 3, HM = 6, PH = 9, LY = 10;

const Row rows[] =
{
    // ------------------------------------------------------------- all-time greats
    { "The four-chord song", "I V vi IV", MA, GR|PO|RK, "Let It Be, With or Without You" },
    { "The four-chord song, from the minor", "vi IV I V", MA, GR|PO|EL|RK, "Save Tonight" },
    { "Doo-wop", "I vi IV V", MA, GR|PO|RB, "The 1950s changes. Stand by Me" },
    { "Pop punk turn", "IV I V vi", MA, GR|PO|RK, "" },
    { "Three chords and the truth", "I IV V IV", MA, GR|RK|BL, "Wild Thing" },
    { "La Bamba", "I:2 IV:2 V", MA, GR|LA|RK, "La Bamba, Twist and Shout" },
    { "Twelve-bar blues", "I7:16 IV7:8 I7:8 V7:4 IV7:4 I7:4 V7:4", 7, GR|BL|RK, "The root of rock and roll" },
    { "Two five one", "ii7 V7 Imaj7:8", MA, GR|JZ, "The backbone of jazz" },
    { "Canon in D", "I V vi iii IV I IV V", MA, GR|CL|PO, "Pachelbel" },
    { "Andalusian fall", "i bVII bVI V", HM, GR|LA|RK|HH, "Hit the Road Jack" },
    { "Watchtower", "i:2 bVII:2 bVI:2 bVII:2", MI, GR|RK, "All Along the Watchtower" },
    { "Royal road", "IVmaj7 V7 iii7 vi7", MA, GR|PO|JZ, "The backbone of Japanese pop" },
    { "Just the two of them", "IVmaj7 III7 vi7 v7:2 I7:2", MA, GR|RB|LF|HH, "Just the Two of Us. Sampled forever" },
    { "The creep", "I III IV iv", MA, GR|RK|LF, "Creep" },
    { "Autumn circle", "iv7 bVII7 bIIImaj7 bVImaj7 ii7b5 V7 i7:8", HM, GR|JZ, "Autumn Leaves" },
    { "Surviving circle", "i iv bVII bIIImaj7 bVImaj7 ii7b5 Vsus4 V", HM, GR|RB|EL, "I Will Survive" },
    { "Mad worlds", "i bIII bVII IV", DO, GR|PO|CI|RK, "Mad World, Boulevard of Broken Dreams" },
    { "Epic minor", "i bVI bIII bVII", MI, GR|PO|CI|EL|RK, "Zombie. The film trailer loop" },
    { "Rhythm changes", "I6:2 vi7:2 ii7:2 V7:2 iii7:2 VI7:2 ii7:2 V7:2", MA, GR|JZ, "I Got Rhythm" },
    { "Passamezzo", "i bVII i V bIII bVII i:2 V:2 i", HM, GR|CL, "Greensleeves era" },

    // ------------------------------------------------------------ hip hop and trap
    { "Two-chord menace", "i:8 bVI:8", MI, HH|CI, "" },
    { "Trap staircase", "i:8 bVI bVII", MI, HH|EL, "" },
    { "Minor seesaw", "i iv i V", HM, HH|CI, "" },
    { "Dark drill slide", "i bVI:4 iv:4 V:4", HM, HH|CI, "" },
    { "Half-step threat", "i:8 bII:8", PH, HH|CI, "Phrygian. Instant tension" },
    { "Half-step and home", "i bII i bvii", PH, HH|CI|OD, "" },
    { "West coast stroll", "i7:8 iv7:8", DO, HH|RB, "G-funk territory" },
    { "Low rider", "i7 IV9 i7 IV9", DO, HH|RB, "Dorian groove" },
    { "Dusty loop", "i9 iv9 bVII9 bIIImaj9", MI, HH|LF|JZ, "Sample-chop colour" },
    { "Jazz cellar", "ii9 V13 Imaj9 VI7b9", MA, HH|JZ|LF, "" },
    { "Rhodes after dark", "i9 bVImaj9 iv9 V7#9", HM, HH|RB|LF, "" },
    { "Southern organ", "i bVII IV i", DO, HH|GO, "" },
    { "Stadium anthem", "bVI bVII i:8", MI, HH|EL|RK, "" },
    { "Victory lap", "bVI bVII i bIII", MI, HH|PO|EL, "" },
    { "Sad autotune", "bVImaj7 bIII bVII i", MI, HH|RB, "" },
    { "Emo rap loop", "IVmaj7 I V vi", MA, HH|RK|LF, "" },
    { "Cloud drift", "bVImaj7:8 i7:8", MI, HH|LF, "" },
    { "Plug glass", "IVmaj9 iii7 vi9 V", MA, HH|LF|RB, "" },
    { "Plug sparkle", "IVmaj9 iii7 ii9 Imaj9", MA, HH|LF|RB, "" },
    { "Memphis tape", "i:2 bII:2 i:2 bvii:2", PH, HH|CI, "" },
    { "Horror strings", "i bVI #ivdim V", HM, HH|CI, "" },
    { "Piano hustle", "i v bVI iv", MI, HH|PO, "" },
    { "Crown", "i bIII iv bVI", MI, HH|CI, "" },
    { "Street sermon", "i iv bVI V7", HM, HH|GO, "" },
    { "Reflective verse", "vi iii IV I", MA, HH|PO, "" },
    { "Chipmunk soul", "Imaj7 iii7 vi7 V7sus4", MA, HH|RB, "" },
    { "Luxury rap", "ii9 iii7 IVmaj9 V9sus4", MA, HH|RB, "" },
    { "Cold piano", "i bVI i V", HM, HH|CI|CL, "" },
    { "Double-time dread", "i:2 i:2 bVI:2 V:2", HM, HH|EL, "" },
    { "Night drive", "iv i bVI bVII", MI, HH|EL|LF, "" },
    { "Detroit march", "i bVI bIII V", HM, HH|RK|CI, "" },

    // ---------------------------------------------------------------- R&B and soul
    { "Neo-soul glide", "ii9 V13 Imaj9 vi9", MA, RB|JZ|LF, "" },
    { "Velvet walk", "Imaj7 iii7 vi7 IVmaj7", MA, RB|PO|LF, "" },
    { "Walk down slow", "IVmaj7 iii7 ii7 Imaj7", MA, RB|GO|LF, "" },
    { "Late call", "i9 iv9 i9 v7", MI, RB, "" },
    { "Silk minor", "bVImaj9 v7 i9 bIIImaj7", MI, RB|LF, "" },
    { "Bedroom major", "Imaj9:8 IVmaj9:8", MA, RB|LF, "" },
    { "Slow jam turnaround", "Imaj7 vi9 ii9 V13", MA, RB|JZ, "" },
    { "Minor four tears", "Imaj7 I7 IVmaj7 iv6", MA, RB|GO|GR, "The borrowed iv does the crying" },
    { "Backdoor home", "Imaj7 iv7 bVII9 Imaj7", MA, RB|JZ, "The backdoor cadence" },
    { "Motown climb", "I ii iii IV", MA, RB|PO, "" },
    { "Soul strut", "I iii IV V", MA, RB|PO, "" },
    { "Passing diminished", "Imaj7 #idim7 ii7 V7", MA, RB|JZ|GO, "" },
    { "Chromatic velvet", "iii9 biii9 ii9 V7alt", MA, RB|JZ, "Slides down in half steps" },
    { "Quiet storm", "ii9 iii7 IVmaj9 iii7", MA, RB|LF, "" },
    { "Two-chord soul", "ii7:8 V9:8", MX, RB|HH|JZ, "" },
    { "Love in the sixth", "IVmaj9 V9sus4 iii7 vi9", MA, RB|PO, "" },
    { "Erotic city bus", "i11 IV13 i11 bVImaj7", DO, RB|EL, "" },
    { "New jack bounce", "i7 bVII bVImaj7 V7#9", HM, RB|HH, "" },
    { "Falsetto", "bVImaj7 bVII i7 v7", MI, RB|PO, "" },
    { "Alternative R&B", "i9:8 bVImaj7#11:8", MI, RB|HH|CI, "" },
    { "Slow burn", "vi9 ii9 IVmaj9 iii7:2 III7#5:2", MA, RB|LF, "" },
    { "Candlelight", "Imaj9 v9:2 I13:2 IVmaj9 iv6", MA, RB|JZ|GO, "" },

    // ------------------------------------------------------------------------- pop
    { "Sensitive song", "vi V IV V", MA, PO|RK, "" },
    { "Bright opener", "I IV vi V", MA, PO|RK, "" },
    { "Lift-off chorus", "IV V vi I", MA, PO|EL, "" },
    { "Hopeful rise", "IV V I vi", MA, PO, "" },
    { "Big ballad", "I iii vi IV", MA, PO, "" },
    { "Campfire", "I V IV V", MA, PO|RK, "" },
    { "Sunday radio", "I V ii IV", MA, PO|RK, "" },
    { "Stepping bass", "I ii vi IV", MA, PO, "" },
    { "Heart on sleeve", "vi IV V I", MA, PO, "" },
    { "Never resolves", "IV vi V:8", MA, PO|EL, "" },
    { "Summer loop", "I vi ii V", MA, PO|JZ, "" },
    { "Dance floor cry", "vi I V IV", MA, PO|EL, "" },
    { "City pop", "IVmaj9 III7#9 vi9 I9", MA, PO|RB|LF, "Tokyo, 1982" },
    { "City lights", "IVmaj7 V7 iii7 VI7", MA, PO|JZ|RB, "" },
    { "K-pop pre-chorus", "IV V III vi", MA, PO|EL, "" },
    { "Key-change bait", "IV V iii VI", MA, PO, "" },
    { "Minor pop", "i bVI bVII v", MI, PO|EL, "" },
    { "Power ballad", "I V vi iii IV I ii V", MA, PO|RK, "" },
    { "Swedish chorus", "vi IV I V:2 III:2", MA, PO|EL, "" },
    { "Teardrop", "I IV iv I", MA, PO|RB, "" },
    { "Storyteller", "I V vi I IV I ii V", MA, PO, "" },
    { "Teen movie", "I IV I V", MA, PO|RK, "" },

    // ------------------------------------------------------------------------ jazz
    { "Minor two five one", "ii7b5 V7b9 i6:8", HM, JZ|LA, "" },
    { "Turnaround", "Imaj7 VI7b9 ii7 V7", MA, JZ|RB, "" },
    { "Long turnaround", "iii7 VI7b9 ii7 V7", MA, JZ, "" },
    { "Tritone slide", "ii9 bII7 Imaj9:8", MA, JZ|LF, "Swap the V for its tritone twin" },
    { "Tritone turnaround", "Imaj7 bIII7 bVImaj7 bII7", MA, JZ, "" },
    { "Fly me", "vi7 ii7 V7 Imaj7 IVmaj7 vii7b5 III7 vi7", MA, JZ|GR, "Fly Me to the Moon" },
    { "So modal", "i11:16 bii11:8 i11:8", DO, JZ|LF, "Two chords, half a step apart" },
    { "Giant leaps", "Imaj7:2 bIII7:2 bVImaj7:2 VII7:2 IIImaj7 bvii7:2 bIII7:2", MA, JZ|OD, "Keys a major third apart" },
    { "Bossa nights", "Imaj7:8 II7:8 ii7 bII7 Imaj7 bII7", MA, JZ|LA|GR, "Girl from Ipanema opening" },
    { "Blue bossa", "i7 iv7 ii7b5:2 V7b9:2 i7", HM, JZ|LA, "" },
    { "Jazz blues", "I7 IV7 I7:8 IV7:8 I7 VI7 ii7 V7 I7:2 VI7:2 ii7:2 V7:2", MX, JZ|BL, "" },
    { "Minor blues", "i7:16 iv7:8 i7:8 bVI7 V7 i7:8", MI, JZ|BL, "" },
    { "Coltrane light", "ii9 V13 bVImaj7 bII7", MA, JZ|OD, "" },
    { "Ladybird", "Imaj7 bIIImaj7 bVImaj7 bIImaj7", MA, JZ|LF, "" },
    { "Cherokee drift", "Imaj7 v7:2 I7:2 IVmaj7 bVII7", MA, JZ, "" },
    { "Misty descent", "Imaj7 v7:2 I7:2 IVmaj7 iv7:2 bVII7:2 Imaj7:2 vi7:2 ii7:2 V7:2", MA, JZ, "" },
    { "Cool waltz of fourths", "iii7:2 vi7:2 ii7:2 V7:2 Imaj7:2 IVmaj7:2 vii7b5:2 III7:2", MA, JZ, "" },
    { "Smoky ending", "Imaj7 #idim7 ii7 #iidim7 iii7 VI7 ii7 V7", MA, JZ|GO, "" },

    // ---------------------------------------------------------------------- gospel
    { "Church walk-up", "I I7 IV #ivdim7 I VI7 II7 V7", MA, GO|BL, "" },
    { "Praise break", "I:2 IV:2 I:2 V:2", MA, GO, "" },
    { "Seven three six", "vii7b5 III7 vi7 I7", MA, GO|RB, "The 7-3-6" },
    { "Two five one, Sunday", "ii9 V13 Imaj9 I7#5", MA, GO|RB, "" },
    { "Amen", "I:8 IV I", MA, GO|CL|GR, "The plagal cadence" },
    { "Altar call", "IVmaj9 iii7 vi9 II9 ii9 V9sus4 Imaj9:8", MA, GO|RB, "" },
    { "Testify", "I III7 vi IV", MA, GO|RB|PO, "" },
    { "Shout minor", "i iv i V7", HM, GO|HH, "" },
    { "Choir lift", "IV #vdim7 vi I", MA, GO|RB, "" },
    { "Grace", "I:8 IV I I:8 V:8", MA, GO|CL, "" },
    { "Higher ground", "I bVII IV I", MX, GO|RK, "" },
    { "Organ breakdown", "I7 IV7 I7 bVII", MX, GO|BL, "" },
    { "Benediction", "Imaj9 iii7 IVmaj9 iv6 Imaj9:8 V9sus4:8", MA, GO|RB, "" },

    // ----------------------------------------------------------------------- blues
    { "Quick-change blues", "I7 IV7 I7:8 IV7:8 I7:8 V7 IV7 I7 V7", 7, BL|RK, "" },
    { "Eight-bar blues", "I7 V7 IV7:8 I7 V7 I7 V7", 7, BL, "Key to the Highway" },
    { "Slow minor blues", "i7:8 iv7 i7 bVI7 V7 i7:8", MI, BL|RB, "" },
    { "Shuffle", "I7:8 IV7 I7", MX, BL|RK, "" },
    { "Delta drone", "I7:8 bIII IV", MX, BL|RK, "" },
    { "Sharp nine", "I7#9:8 bIII IV", 7, BL|RK, "Purple Haze flavour" },
    { "Ragtime circle", "III7 VI7 II7 V7", MA, BL|JZ, "" },
    { "Salty dog", "I VI7 II7 V7", MA, BL|GO, "" },
    { "Barroom", "I7 IV7 V7 I7", 7, BL|RK, "" },

    // ------------------------------------------------------------------------ rock
    { "Mixolydian swagger", "I bVII IV I", MX, RK|GR, "Sympathy for the Devil" },
    { "Double plagal", "I:2 bVII:2 IV", MX, RK, "" },
    { "Southern road", "I bVII IV IV", MX, RK, "" },
    { "Grunge lurch", "I bIII IV bVI", MI, RK|OD, "" },
    { "Power riff", "I5 bIII5 IV5:8", MI, RK|EL, "" },
    { "Metal gallop", "I5:8 bVI5 bVII5", MI, RK|CI, "" },
    { "Arena four", "i bVII IV bVI", DO, RK, "" },
    { "Desert highway", "i bVII bIII IV", DO, RK, "" },
    { "Britpop", "I V II IV", LY, RK|PO, "" },
    { "Psychedelic", "I II IV I", LY, RK|LF, "" },
    { "Flat six hero", "I bVI bVII I", MA, RK|CI, "The level-complete cadence" },
    { "Hotel corridor", "i V bVII IV bVI bIII iv V", HM, RK|GR|LA, "Hotel California" },
    { "Indie shimmer", "Iadd9 iii7 IVadd9 IVadd9", MA, RK|LF, "" },
    { "Post-rock bloom", "vi IV I iii", MA, RK|CI, "" },
    { "Punk sprint", "I5 V5 bVI5 IV5", MI, RK, "" },
    { "Surf", "i bVII bVI V7", HM, RK|LA, "" },
    { "Acoustic heart", "I Vsus4 vi7 IVadd9", MA, RK|PO, "" },

    // ------------------------------------------------------------------ electronic
    { "Festival drop", "bVI bVII i v", MI, EL|PO, "" },
    { "Trance gate", "i bVI bIII bVII", MI, EL, "" },
    { "Uplifter", "vi IV I V", MA, EL, "" },
    { "Deep house", "i9:8 iv9:8", MI, EL|RB, "" },
    { "House stabs", "i7 ii7 biii7 ii7", DO, EL|JZ, "One shape, slid around" },
    { "UK garage", "iv9 V7#9 i9 bVImaj7", HM, EL|RB, "" },
    { "French filter", "IVmaj7 iii7 vi7 ii7", MA, EL|RB, "" },
    { "Synthwave", "i bVI bVII iv", MI, EL|CI, "" },
    { "Neon highway", "bVI bVII i i", MI, EL|CI, "" },
    { "Future bass", "IVmaj9 V6 iii7 vi9", MA, EL|PO, "" },
    { "Future bass tears", "IVmaj7 I6 V vi7", MA, EL|PO, "" },
    { "Liquid drum and bass", "bVImaj7 bVII i9 bIII", MI, EL|LF, "" },
    { "Techno two-step", "i:8 bII:4 i:4", PH, EL|CI, "" },
    { "Eurodance", "i bVII bVI bVII", MI, EL|PO, "" },
    { "Jersey bounce", "vi7 IVmaj7 V Imaj7", MA, EL|HH|RB, "" },
    { "Melodic techno", "i i bVI iv", MI, EL|CI, "" },
    { "Progressive climb", "i bIII bVII iv", MI, EL, "" },

    // -------------------------------------------------------------- latin and afro
    { "Reggaeton classic", "i bVI bIII bVII", MI, LA, "" },
    { "Perreo", "i iv bVII bIII", MI, LA|HH, "" },
    { "Bachata", "i iv V7 i", HM, LA, "" },
    { "Salsa montuno", "i iv V7 iv", HM, LA, "" },
    { "Montuno major", "I IV V7 IV", MA, LA, "Guantanamera shape" },
    { "Son cubano", "I:2 IV:2 V7", MA, LA, "" },
    { "Bolero", "i iv7 bVII7 bIIImaj7 bVImaj7 ii7b5 V7:8", HM, LA|JZ, "" },
    { "Tango", "i iv V7 i bVI iv V7 i", HM, LA|CL, "" },
    { "Flamenco gate", "I bII I bII", 100, LA|CI|OD, "Phrygian dominant" },
    { "Cumbia", "i bIII bVII i", MI, LA, "" },
    { "Samba sun", "Imaj7 VI7 ii7 V7", MA, LA|JZ, "" },
    { "Amapiano dusk", "i9 bVImaj9 bVII iv9", MI, LA|EL|RB, "" },
    { "Amapiano keys", "IVmaj9 V6 iii7 vi9", MA, LA|EL|RB, "" },
    { "Afrobeats sunrise", "IV V vi iii", MA, LA|PO, "" },
    { "Afrobeats two-step", "vi IV V iii", MA, LA|PO, "" },
    { "Highlife", "I IV V I", MA, LA, "" },
    { "Afrobeat engine", "i7:8 IV9:8", DO, LA|RB, "" },
    { "Dancehall", "i bVII i bVII", MI, LA|HH, "" },
    { "One drop", "I IV I V", MA, LA, "" },
    { "Roots minor", "i iv i iv", MI, LA, "" },
    { "Desert wind", "i bII bvii i", PH, LA|CI|OD, "" },

    // ---------------------------------------------------------- dark and cinematic
    { "Time slows", "i v bVII IV", DO, CI|EL, "" },
    { "Hero returns", "bVI bVII I I", MA, CI|RK, "" },
    { "Villain enters", "i bvi i bvi", HM, CI|OD, "Two minor chords a third apart" },
    { "Space opera", "I bIII I bVI", MA, CI|OD, "Chromatic mediants" },
    { "Wonder", "I II I II", LY, CI|LF, "Lydian. Eyes open" },
    { "Magic castle", "I bIII bVII IV", MX, CI|RK, "" },
    { "Tritone terror", "i #iv i #iv", MI, CI|OD, "" },
    { "Slow funeral", "i V i iv", HM, CI|CL, "" },
    { "Requiem", "i bVI iv V", HM, CI|CL, "" },
    { "Ice field", "imaj7 bVImaj7 iv6 V7b9", HM, CI|JZ, "" },
    { "Last light", "I iv I iv", MA, CI|LF, "" },
    { "Memory", "IVmaj7 iv6 Imaj7 vi7", MA, CI|LF|RB, "" },
    { "Descending lament", "i Vadd9 bVII IV bVI i iv V", HM, CI|CL, "Bass steps down forever" },
    { "Spy", "i:2 bVI:2 i6:2 bVI:2", MI, CI|JZ, "" },
    { "Interstellar", "IV V vi V", MA, CI, "" },
    { "Ruins", "i bII bIII bII", PH, CI|OD, "" },

    // ------------------------------------------------------------ lo-fi and dreamy
    { "Rainy window", "ii9 V9 Imaj9 vi9", MA, LF|JZ, "" },
    { "Coffee steam", "Imaj7 vi7 ii7 V7", MA, LF|JZ, "" },
    { "Homework beat", "IVmaj7 iii7 vi7 V", MA, LF|HH, "" },
    { "3 a.m.", "i9 bIIImaj7 bVImaj7 v7", MI, LF|HH|RB, "" },
    { "Floating fourths", "IVmaj9:8 Imaj9:8", MA, LF|RB, "" },
    { "Soft landing", "Imaj9 IVmaj7 iii7 vi9", MA, LF|RB, "" },
    { "Vaporwave mall", "Imaj7 IVmaj7 bVIImaj7 IVmaj7", MX, LF|OD, "" },
    { "Dream staircase", "Imaj7 II Imaj7 bIImaj7", LY, LF|OD, "" },
    { "Polaroid", "iii7 vi7 IVmaj7 iv6", MA, LF|RB, "" },
    { "Shoegaze", "Imaj7 iii IVmaj7 iv", MA, LF|RK, "" },
    { "Night bus", "i7 iv7 bVImaj7 bIIImaj7", MI, LF|HH, "" },

    // ------------------------------------------------------------------- classical
    { "Circle of fifths", "i iv bVII bIII bVI iidim V i", HM, CL|GR|CI, "" },
    { "Romanesca", "bIII bVII i V", HM, CL, "" },
    { "La Folia", "i V i bVII bIII bVII i V", HM, CL|GR, "Four centuries of variations" },
    { "Moonlit", "i:8 bVI:2 bII:2 V", HM, CL|CI, "Moonlight Sonata opening shape" },
    { "Neapolitan sixth", "i bII V i", HM, CL|CI, "" },
    { "Perfect cadence", "I IV V I", MA, CL, "" },
    { "Deceptive cadence", "I IV V vi", MA, CL|PO, "" },
    { "Monte", "I7 IV II7 V", MA, CL, "Sequence climbing by step" },
    { "Fonte", "VI7 ii V7 I", MA, CL|JZ, "Sequence falling by step" },
    { "Baroque sequence", "I IV viidim iii vi ii V I", MA, CL, "" },
    { "Impressionist", "Imaj9 bIIImaj9 bVImaj9 bIImaj9", MA, CL|JZ|LF, "Parallel ninths" },

    // ----------------------------------------------------------------- off the map
    { "Lydian balloon", "Imaj7#11:8 II:8", LY, OD|LF, "" },
    { "Dorian sunrise", "i ii bIII IV", DO, OD|RK|LF, "" },
    { "Phrygian temple", "i bII bIII bII", PH, OD|CI, "" },
    { "Thirds wheel", "I III bVI I", MA, OD|CI, "Divides the octave in three" },
    { "Minor thirds wheel", "I bIII #IV VI", MA, OD|CI, "Divides the octave in four" },
    { "Whole-tone haze", "I+ II+ III+ II+", 101, OD, "" },
    { "Mirror", "i I i I", MI, OD, "Same root, two moods" },
    { "Chromatic creep", "i bii ii bii", MI, OD|CI, "" },
    { "Suspended animation", "Isus2 bVIIsus2 IVsus2 Isus2", MX, OD|LF|RK, "" },
    { "Quartal city", "i11 bIII6/9 iv11 bVII9sus4", MI, OD|JZ|RB, "" },
    { "Altered states", "i9 V7alt i9 bII7b5", HM, OD|JZ, "" },
    { "Reverse four-chord", "IV vi V I", MA, OD|PO, "" },

    // ------------------------------------------------------------ guitar and folk
    // Patterns a guitarist falls into because the chords sit under the fingers. Songs named are examples, not copies.
    { "Rising Sun", "i bIII IV bVI i bIII V V", MI, GU|GR|BL|RK, "House of the Rising Sun. Folk, then the 1960s" },
    { "Hey Joe cycle", "bVI bIII bVII IV I", MX, GU|GR|RK|BL, "Hey Joe. Falling fifths all the way home" },
    { "Heaven's door", "I V ii7 I V IV", MA, GU|GR|RK, "Knockin' on Heaven's Door" },
    { "Southern rock", "I bVII IV I", MX, GU|RK|GR, "Sweet Home Alabama" },
    { "Boom-chick", "I IV I V", MA, GU|GR, "Johnny Cash and the country shuffle" },
    { "Campfire standard", "I V vi IV", MA, GU|GR|PO, "Capo anywhere and sing" },
    { "Hallelujah", "I vi I vi IV V I V I IV V vi IV V III7 vi", MA, GU|GR|GO, "The slow waltz climb" },
    { "Twelve-bar on guitar", "I7:4 IV7:4 I7:8 IV7:8 I7:8 V7:4 IV7:4 I7:4 V7:4", 7, GU|BL|GR|RK, "Twelve bars, with the IV in bar two" },
    { "Minor blues in the dark", "i7:16 iv7:8 i7:8 bVI7:4 V7:4 i7:4 V7:4", 7, GU|BL|CI, "Twelve bars in the dark" },
    { "Ragtime strum", "III7:2 VI7:2 II7:2 V7:2 I:4", MA, GU|JZ|GR, "Dominants falling by fifths. Stride and ragtime" },
    { "Country gospel", "I IV I V I IV V I", MA, GU|GO|GR, "The church and the porch" },
    { "Folk waltz", "I:2 V7:2 I:2 IV:2", MA, GU|GR, "Three beats to the bar? Set the rate to 1/4" },
};
}

const std::vector<Progression>& library()
{
    static const std::vector<Progression> lib = []
    {
        std::vector<Progression> v;
        for (const auto& r : rows)
        {
            Progression p;
            p.name = r.name; p.roman = r.roman; p.note = r.note; p.tags = r.tags; p.scale = r.scale;
            if (! parseRoman (p.roman, p.chords)) { jassertfalse; DBG ("Bad progression: " << p.name); continue; }
            if (p.scale >= 100)
            {
                const juce::String want (p.scale == 100 ? "Phrygian dominant" : "Whole tone");
                for (size_t i = 0; i < scales().size(); ++i) if (scales()[i].name == want) p.scale = (int) i;
            }
            p.minor = isMinorMask (scales()[(size_t) p.scale].mask);
            for (const auto& c : p.chords) if (c.semi == 0) { p.minor = chordType (c.type).minorish; break; }
            v.push_back (std::move (p));
        }
        return v;
    }();
    return lib;
}
}
