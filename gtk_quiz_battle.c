// quiz_ui.c
// Compile: gcc quiz_ui.c -o quiz_ui `pkg-config --cflags --libs gtk+-3.0`

#include <gtk/gtk.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_PLAYER_NAME 50
#define NUM_OPTIONS 4
#define MAX_TIMER 15

// Questions
typedef struct {
    char *question;
    char *options[NUM_OPTIONS];
    char correct_answer; // 'A'..'D'
    char *category;
    int difficulty;
} Question;

// Leaderboard 
typedef struct {
    char name[MAX_PLAYER_NAME];
    int score;
} LeaderboardEntry;

// --- Globals ---
GtkWidget *main_window;
GtkWidget *main_container;
Question *questions = NULL;
int num_questions = 0;

Question **quiz_order = NULL;
int quiz_count = 0;
int current_quiz_index = 0;
int score = 0;
int remaining_time_for_timer = MAX_TIMER;
guint timer_source_id = 0;

GtkWidget *timer_label;
GtkWidget *feedback_label;
GPtrArray *option_buttons = NULL;

char selected_category[64] = "Mixed";
char player_name[MAX_PLAYER_NAME] = "Player";

GPtrArray *leaderboard = NULL; // array of LeaderboardEntry*

// Lifelines
int lifeline_5050_used = 0;
int lifeline_skip_used = 0;

// Skip lifeline variables
int skipped_question_index = -1;
Question *extra_question = NULL;
int extra_question_asked = 0;

// --- Prototypes ---
void loadQuestions();
void show_main_menu(GtkWidget *widget, gpointer data);
void show_leaderboard_dialog();
void show_category_dialog_and_start();
void setup_quiz_screen_for_category(const char *category);
gboolean display_question(gpointer data);
void check_answer(GtkWidget *widget, gpointer data);
void display_end_screen();
void clear_container(GtkWidget *container);
void show_username_dialog();
void start_timer();
gboolean update_timer(gpointer data);
void use_5050_lifeline();
void use_skip_lifeline();
void show_feedback(const char *message, gboolean correct);
gint compare_leaderboard(gconstpointer a, gconstpointer b);

// ------------------- Load sample questions -------------------
void loadQuestions() {
    static Question sample_q[] = {
        // Science (8)
        {"Which planet is known as the Red Planet?", {"Earth","Mars","Jupiter","Venus"},'B',"Science",1},
        {"What is the chemical symbol for Gold?", {"Go","Gd","Au","Ag"},'C',"Science",1},
        {"What is the largest mammal?", {"Elephant","Blue Whale","Giraffe","Polar Bear"},'B',"Science",2},
        {"Water boils at what temperature (C)?", {"90","100","120","80"},'B',"Science",1},
        {"Which gas do plants absorb?", {"Oxygen","Carbon Dioxide","Nitrogen","Hydrogen"},'B',"Science",1},
        {"What particle has a negative charge?", {"Proton","Neutron","Electron","Photon"},'C',"Science",1},
        {"Which organ pumps blood?", {"Liver","Heart","Kidney","Lung"},'B',"Science",1},
        {"The chemical formula H2O represents?", {"Oxygen","Water","Hydrogen","Hydroxide"},'B',"Science",1},

        // Arts (8)
        {"Who painted the Mona Lisa?", {"Van Gogh","Picasso","Da Vinci","Michelangelo"},'C',"Arts",2},
        {"The Starry Night is painted by?", {"Van Gogh","Picasso","Da Vinci","Rembrandt"},'A',"Arts",2},
        {"Which art style is Picasso famous for?", {"Cubism","Impressionism","Realism","Surrealism"},'A',"Arts",2},
        {"Sculptor of David is?", {"Michelangelo","Rodin","Donatello","Bernini"},'A',"Arts",2},
        {"Famous Russian composer of Swan Lake?", {"Tchaikovsky","Mozart","Beethoven","Chopin"},'A',"Arts",2},
        {"Theater originated from which country?", {"Greece","Italy","France","Egypt"},'A',"Arts",2},
        {"Which artist cut off his ear?", {"Van Gogh","Picasso","Da Vinci","Munch"},'A',"Arts",2},
        {"Famous surrealist artist?", {"Dali","Monet","Warhol","Rembrandt"},'A',"Arts",2},

        // General Knowledge (8)
        {"In which year did WWII end?", {"1945","1939","1950","1941"},'A',"General Knowledge",3},
        {"Who invented the telephone?", {"Bell","Edison","Tesla","Newton"},'A',"General Knowledge",2},
        {"What is the currency of Japan?", {"Yuan","Dollar","Yen","Rupee"},'C',"General Knowledge",1},
        {"Fastest land animal?", {"Cheetah","Lion","Tiger","Horse"},'A',"General Knowledge",2},
        {"The tallest mountain?", {"Everest","K2","Kilimanjaro","Makalu"},'A',"General Knowledge",2},
        {"Olympics are held every?", {"2 years","3 years","4 years","5 years"},'C',"General Knowledge",1},
        {"Who wrote Hamlet?", {"Shakespeare","Dickens","Tolstoy","Hemingway"},'A',"General Knowledge",2},
        {"Which country gifted Statue of Liberty?", {"France","UK","Germany","USA"},'A',"General Knowledge",1},

        // Geography (8)
        {"What is the capital of France?", {"Paris","London","Berlin","Rome"},'A',"Geography",1},
        {"Which river runs through London?", {"Thames","Severn","Mersey","Clyde"},'A',"Geography",2},
        {"Which is the largest ocean?", {"Atlantic","Indian","Pacific","Arctic"},'C',"Geography",2},
        {"Mount Everest is in which country?", {"Nepal","China","India","Bhutan"},'A',"Geography",2},
        {"Which desert is the largest?", {"Sahara","Gobi","Kalahari","Arabian"},'A',"Geography",2},
        {"Which continent has most countries?", {"Africa","Europe","Asia","South America"},'A',"Geography",2},
        {"Which is the longest river?", {"Amazon","Nile","Yangtze","Mississippi"},'B',"Geography",2},
        {"Which country is known as the Land of Rising Sun?", {"China","Japan","Thailand","Korea"},'B',"Geography",1}
    };

    num_questions = sizeof(sample_q)/sizeof(Question);

    //allocate memory for questions
    questions = malloc(sizeof(Question)*num_questions);

     // Copy sample questions to allocated memory
    for (int i=0;i<num_questions;i++){
        questions[i].question = g_strdup(sample_q[i].question);
        questions[i].category = g_strdup(sample_q[i].category);
        questions[i].correct_answer = sample_q[i].correct_answer;
        questions[i].difficulty = sample_q[i].difficulty;
        for (int j=0;j<NUM_OPTIONS;j++)
            questions[i].options[j] = g_strdup(sample_q[i].options[j]);
    }
}

// ------------------- Clear container -------------------
//remove content to prepare a new container
void clear_container(GtkWidget *container){
    GList *children = gtk_container_get_children(GTK_CONTAINER(container));
    for (GList *iter=children; iter!=NULL; iter=g_list_next(iter)){
        gtk_widget_destroy(GTK_WIDGET(iter->data));
    }
    g_list_free(children);
}

// ------------------- Username input dialog -------------------
void show_username_dialog(){
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Enter Your Name", GTK_WINDOW(main_window),
        GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT,"_OK",GTK_RESPONSE_OK,NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), player_name);
    gtk_container_add(GTK_CONTAINER(content), entry);
    gtk_widget_show_all(dialog);

    int resp = gtk_dialog_run(GTK_DIALOG(dialog));
    if(resp == GTK_RESPONSE_OK){
        const char *text = gtk_entry_get_text(GTK_ENTRY(entry));
        strncpy(player_name, text, MAX_PLAYER_NAME - 1);
        player_name[MAX_PLAYER_NAME - 1] = '\0';
    }
    gtk_widget_destroy(dialog);
}

// Compare leaderboard entries for descending order
gint compare_leaderboard(gconstpointer a, gconstpointer b){
    LeaderboardEntry *e1 = *(LeaderboardEntry**)a;
    LeaderboardEntry *e2 = *(LeaderboardEntry**)b;
    
    // For descending order (highest scores first)
    if (e1->score > e2->score) return -1;  // e1 comes before e2
    if (e1->score < e2->score) return 1;   // e1 comes after e2
    return 0;  // equal scores
}

// ------------------- Leaderboard -------------------
void show_leaderboard_dialog(){
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Leaderboard", GTK_WINDOW(main_window),
        GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT,"_Close",GTK_RESPONSE_CLOSE,NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
    gtk_container_add(GTK_CONTAINER(content), vbox);

    if(leaderboard && leaderboard->len>0){
        // Sort the leaderboard by score (highest to lowest)
        g_ptr_array_sort(leaderboard, compare_leaderboard);
        
        for(guint i=0;i<leaderboard->len;i++){
            LeaderboardEntry *e = g_ptr_array_index(leaderboard,i);
            gchar *txt = g_strdup_printf("%d. %s  -->  %d pts", i+1, e->name, e->score);
            GtkWidget *lbl = gtk_label_new(txt);
            g_free(txt);
            gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
        }
    } else {
        GtkWidget *lbl = gtk_label_new("No entries yet.");
        gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
    }

    gtk_widget_show_all(dialog);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

// ------------------- Quit button helper -------------------
void add_quit_button(GtkWidget *container){
    GtkWidget *quit_btn = gtk_button_new_with_label("Quit Game / Return to Start");
    gtk_widget_set_size_request(quit_btn,220,40);
    g_signal_connect_swapped(quit_btn,"clicked",G_CALLBACK(show_main_menu),NULL);
    gtk_box_pack_start(GTK_BOX(container), quit_btn,FALSE,FALSE,6);
}

// ------------------- Shuffle helper -------------------
static void shuffle_ptr_array(Question **arr, int n){
    if(n<=1) return;
    for(int i=n-1;i>0;i--){
        int j = rand()%(i+1);
        Question *tmp = arr[i]; arr[i]=arr[j]; arr[j]=tmp;
    }
}

// ------------------- Feedback -------------------
void show_feedback(const char *message, gboolean correct){
    gtk_label_set_text(GTK_LABEL(feedback_label), message);

    GtkCssProvider *provider = gtk_css_provider_new();
    GtkStyleContext *context = gtk_widget_get_style_context(feedback_label);

    if(correct)
        gtk_css_provider_load_from_data(provider,
            "label { color: green; font-weight: bold; font-size: 16px; }", -1, NULL);
    else
        gtk_css_provider_load_from_data(provider,
            "label { color: red; font-weight: bold; font-size: 16px; }", -1, NULL);

    gtk_style_context_add_provider(context,
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_USER);

    g_object_unref(provider);
}

// ------------------- Timer -------------------
gboolean update_timer(gpointer data){
    remaining_time_for_timer--;
    gchar txt[32];
    snprintf(txt, sizeof(txt), "Time Left: %ds", remaining_time_for_timer);
    gtk_label_set_text(GTK_LABEL(timer_label), txt);

    if(remaining_time_for_timer <= 0){
        show_feedback("Time Up! Moving to next question...", FALSE);
        current_quiz_index++;
        if(timer_source_id!=0){ g_source_remove(timer_source_id); timer_source_id=0;}
        display_question(NULL);
        return FALSE;
    }
    return TRUE;
}

void start_timer(){
    remaining_time_for_timer = MAX_TIMER;
    if(timer_source_id != 0){
        g_source_remove(timer_source_id);
        timer_source_id = 0;
    }
    timer_source_id = g_timeout_add_seconds(1, update_timer, NULL);
}

// ------------------- 50-50 Lifeline -------------------
void use_5050_lifeline(){
    if(lifeline_5050_used || current_quiz_index >= quiz_count) return;
    lifeline_5050_used = 1;
    
    // Disable the 50-50 button after use
    GtkWidget *btn_5050 = GTK_WIDGET(g_object_get_data(G_OBJECT(main_window), "btn_5050"));
    if(btn_5050) gtk_widget_set_sensitive(btn_5050, FALSE);
    
    Question *q;
    if (extra_question_asked && current_quiz_index >= quiz_count) {
        q = extra_question;
    } else {
        q = quiz_order[current_quiz_index];
    }
    
    int removed = 0;
    for(int i=0;i<NUM_OPTIONS && removed<2;i++){
        if('A'+i != q->correct_answer){
            gtk_widget_set_visible(GTK_WIDGET(g_ptr_array_index(option_buttons,i)), FALSE);
            removed++;
        }
    }
}

// ------------------- Skip Lifeline -------------------
void use_skip_lifeline(){
    if(lifeline_skip_used || current_quiz_index >= quiz_count) return;
    lifeline_skip_used = 1;
    
    // Disable the skip button after use
    GtkWidget *btn_skip = GTK_WIDGET(g_object_get_data(G_OBJECT(main_window), "btn_skip"));
    if(btn_skip) gtk_widget_set_sensitive(btn_skip, FALSE);
    
    // Store which question was skipped
    skipped_question_index = current_quiz_index;
    
    // Find an extra question from the same category that's not already in the quiz
    for(int i = 0; i < num_questions; i++) {
        int already_in_quiz = 0;
        for(int j = 0; j < quiz_count; j++) {
            if(&questions[i] == quiz_order[j]) {
                already_in_quiz = 1;
                break;
            }
        }
        if(!already_in_quiz && strcmp(questions[i].category, selected_category) == 0) {
            extra_question = &questions[i];
            break;
        }
    }
    
    // If no extra question found from same category, use any available question
    if(!extra_question && num_questions > 0) {
        for(int i = 0; i < num_questions; i++) {
            int already_in_quiz = 0;
            for(int j = 0; j < quiz_count; j++) {
                if(&questions[i] == quiz_order[j]) {
                    already_in_quiz = 1;
                    break;
                }
            }
            if(!already_in_quiz) {
                extra_question = &questions[i];
                break;
            }
        }
    }
    
    // If still no extra question found, use the first question
    if(!extra_question && num_questions > 0) {
        extra_question = &questions[0];
    }
    
    // Move to next question
    current_quiz_index++;
    
    if(timer_source_id != 0) { 
        g_source_remove(timer_source_id); 
        timer_source_id = 0;
    }
    display_question(NULL);
}

// ------------------- Display question -------------------
gboolean display_question(gpointer data){
    clear_container(main_container);

    // Check if we need to show the extra question for skipped one
    if(current_quiz_index >= quiz_count && extra_question != NULL && !extra_question_asked) {
        // Show the extra question that replaces the skipped one
        Question *q = extra_question;
        
        start_timer();

        // Initialize option_buttons array
        if(option_buttons){
            g_ptr_array_free(option_buttons, TRUE);
        }
        option_buttons = g_ptr_array_new();

        GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
        gtk_container_add(GTK_CONTAINER(main_container), vbox);
        gtk_widget_set_margin_top(vbox,20);
        gtk_widget_set_margin_start(vbox,20);
        gtk_widget_set_margin_end(vbox,20);

        // Timer label on top-right
        timer_label = gtk_label_new("Time Left: 15s");
        GtkWidget *timer_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
        gtk_box_pack_end(GTK_BOX(timer_box), timer_label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(vbox), timer_box, FALSE, FALSE, 0);

        // Question Label - Mark as replacement for skipped question
        GtkWidget *question_frame = gtk_frame_new(NULL);
        gtk_widget_set_margin_bottom(question_frame,10);
        gtk_frame_set_shadow_type(GTK_FRAME(question_frame), GTK_SHADOW_IN);
        gtk_widget_set_size_request(question_frame, 650, 80);

        GtkWidget *lbl = gtk_label_new(NULL);
        gchar *markup = g_strdup_printf("<b>Q%d (Replacement): %s</b>", skipped_question_index + 1, q->question);
        gtk_label_set_markup(GTK_LABEL(lbl), markup);
        g_free(markup);
        gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
        gtk_container_add(GTK_CONTAINER(question_frame), lbl);
        gtk_box_pack_start(GTK_BOX(vbox), question_frame, FALSE, FALSE, 0);

        // Options
        GtkWidget *options_grid = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(options_grid),10);
        gtk_grid_set_column_spacing(GTK_GRID(options_grid),10);

        gtk_widget_set_halign(options_grid, GTK_ALIGN_CENTER);

        for(int i=0;i<NUM_OPTIONS;i++){
            GtkWidget *btn = gtk_button_new_with_label(q->options[i]);
            gtk_widget_set_size_request(btn,300,50);

            // Style for button hover
            GtkCssProvider *provider = gtk_css_provider_new();
            gtk_css_provider_load_from_data(provider,
                "button { font-size: 16px; background: #E0E0E0; border-radius:8px; }"
                "button:hover { background: #87CEFA; }", -1, NULL);
            gtk_style_context_add_provider(gtk_widget_get_style_context(btn),
                GTK_STYLE_PROVIDER(provider),
                GTK_STYLE_PROVIDER_PRIORITY_USER);
            g_object_unref(provider);

            g_signal_connect(btn,"clicked",G_CALLBACK(check_answer),GINT_TO_POINTER(i));
            gtk_grid_attach(GTK_GRID(options_grid), btn, i%2, i/2, 1, 1);
            g_ptr_array_add(option_buttons, btn);
        }
        gtk_box_pack_start(GTK_BOX(vbox), options_grid, FALSE, FALSE, 0);

        // Feedback Label
        feedback_label = gtk_label_new("");
        gtk_box_pack_start(GTK_BOX(vbox), feedback_label, FALSE, FALSE, 4);

        // Lifeline Heading
        GtkWidget *lifeline_heading = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(lifeline_heading), "<b>Lifelines:</b>");
        gtk_widget_set_margin_top(lifeline_heading,10);
        gtk_box_pack_start(GTK_BOX(vbox), lifeline_heading, FALSE, FALSE, 4);

        // Lifeline buttons
        GtkWidget *lifeline_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,20);

        GtkWidget *btn_5050 = gtk_button_new_with_label("50-50");
        gtk_widget_set_size_request(btn_5050,120,40);
        g_signal_connect(btn_5050,"clicked",G_CALLBACK(use_5050_lifeline),NULL);
        gtk_box_pack_start(GTK_BOX(lifeline_box), btn_5050,FALSE,FALSE,0);

        GtkWidget *btn_skip = gtk_button_new_with_label("Skip");
        gtk_widget_set_size_request(btn_skip,120,40);
        g_signal_connect(btn_skip,"clicked",G_CALLBACK(use_skip_lifeline),NULL);
        gtk_box_pack_start(GTK_BOX(lifeline_box), btn_skip,FALSE,FALSE,0);
        gtk_widget_set_halign(lifeline_box, GTK_ALIGN_CENTER);

        gtk_box_pack_start(GTK_BOX(vbox), lifeline_box, FALSE, FALSE, 0);

        // Store the buttons for later access
        g_object_set_data(G_OBJECT(main_window), "btn_5050", btn_5050);
        g_object_set_data(G_OBJECT(main_window), "btn_skip", btn_skip);

        // Reset button sensitivity at the start of each question
        if(lifeline_5050_used)
            gtk_widget_set_sensitive(btn_5050, FALSE);
        else
            gtk_widget_set_sensitive(btn_5050, TRUE);

        if(lifeline_skip_used)
            gtk_widget_set_sensitive(btn_skip, FALSE);
        else
            gtk_widget_set_sensitive(btn_skip, TRUE);

        add_quit_button(vbox);

        gtk_widget_show_all(main_container);
        return FALSE;
    }
    
    if(current_quiz_index >= quiz_count){
        display_end_screen();
        return FALSE;
    }

    start_timer();

    Question *q = quiz_order[current_quiz_index];

    // Initialize option_buttons array
    if(option_buttons){
        g_ptr_array_free(option_buttons, TRUE);
    }
    option_buttons = g_ptr_array_new();

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
    gtk_container_add(GTK_CONTAINER(main_container), vbox);
    gtk_widget_set_margin_top(vbox,20);
    gtk_widget_set_margin_start(vbox,20);
    gtk_widget_set_margin_end(vbox,20);

    // Timer label on top-right
    timer_label = gtk_label_new("Time Left: 15s");
    GtkWidget *timer_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
    gtk_box_pack_end(GTK_BOX(timer_box), timer_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), timer_box, FALSE, FALSE, 0);

    // Question Label
    GtkWidget *question_frame = gtk_frame_new(NULL);
    gtk_widget_set_margin_bottom(question_frame,10);
    gtk_frame_set_shadow_type(GTK_FRAME(question_frame), GTK_SHADOW_IN);
    gtk_widget_set_size_request(question_frame, 650, 80);

    GtkWidget *lbl = gtk_label_new(NULL);
    gchar *markup = g_strdup_printf("<b>Q%d: %s</b>", current_quiz_index+1, q->question);
    gtk_label_set_markup(GTK_LABEL(lbl), markup);
    g_free(markup);
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    gtk_container_add(GTK_CONTAINER(question_frame), lbl);
    gtk_box_pack_start(GTK_BOX(vbox), question_frame, FALSE, FALSE, 0);

    // Options
    GtkWidget *options_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(options_grid),10);
    gtk_grid_set_column_spacing(GTK_GRID(options_grid),10);

    gtk_widget_set_halign(options_grid, GTK_ALIGN_CENTER);

    for(int i=0;i<NUM_OPTIONS;i++){
        GtkWidget *btn = gtk_button_new_with_label(q->options[i]);
        gtk_widget_set_size_request(btn,300,50);

        // Style for button hover
        GtkCssProvider *provider = gtk_css_provider_new();
        gtk_css_provider_load_from_data(provider,
            "button { font-size: 16px; background: #E0E0E0; border-radius:8px; }"
            "button:hover { background: #87CEFA; }", -1, NULL);
        gtk_style_context_add_provider(gtk_widget_get_style_context(btn),
            GTK_STYLE_PROVIDER(provider),
            GTK_STYLE_PROVIDER_PRIORITY_USER);
        g_object_unref(provider);

        g_signal_connect(btn,"clicked",G_CALLBACK(check_answer),GINT_TO_POINTER(i));
        gtk_grid_attach(GTK_GRID(options_grid), btn, i%2, i/2, 1, 1);
        g_ptr_array_add(option_buttons, btn);
    }
    gtk_box_pack_start(GTK_BOX(vbox), options_grid, FALSE, FALSE, 0);

    // Feedback Label
    feedback_label = gtk_label_new("");
    gtk_box_pack_start(GTK_BOX(vbox), feedback_label, FALSE, FALSE, 4);

    // Lifeline Heading
    GtkWidget *lifeline_heading = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lifeline_heading), "<b>Lifelines:</b>");
    gtk_widget_set_margin_top(lifeline_heading,10);
    gtk_box_pack_start(GTK_BOX(vbox), lifeline_heading, FALSE, FALSE, 4);

    // Lifeline buttons
    GtkWidget *lifeline_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,20);

    GtkWidget *btn_5050 = gtk_button_new_with_label("50-50");
    gtk_widget_set_size_request(btn_5050,120,40);
    g_signal_connect(btn_5050,"clicked",G_CALLBACK(use_5050_lifeline),NULL);
    gtk_box_pack_start(GTK_BOX(lifeline_box), btn_5050,FALSE,FALSE,0);

    GtkWidget *btn_skip = gtk_button_new_with_label("Skip");
    gtk_widget_set_size_request(btn_skip,120,40);
    g_signal_connect(btn_skip,"clicked",G_CALLBACK(use_skip_lifeline),NULL);
    gtk_box_pack_start(GTK_BOX(lifeline_box), btn_skip,FALSE,FALSE,0);
    gtk_widget_set_halign(lifeline_box, GTK_ALIGN_CENTER);

    gtk_box_pack_start(GTK_BOX(vbox), lifeline_box, FALSE, FALSE, 0);

    // Store the buttons for later access
    g_object_set_data(G_OBJECT(main_window), "btn_5050", btn_5050);
    g_object_set_data(G_OBJECT(main_window), "btn_skip", btn_skip);

    // Reset button sensitivity at the start of each question
    if(lifeline_5050_used)
        gtk_widget_set_sensitive(btn_5050, FALSE);
    else
        gtk_widget_set_sensitive(btn_5050, TRUE);

    if(lifeline_skip_used)
        gtk_widget_set_sensitive(btn_skip, FALSE);
    else
        gtk_widget_set_sensitive(btn_skip, TRUE);

    add_quit_button(vbox);

    gtk_widget_show_all(main_container);
    return FALSE;
}

// ------------------- Check answer -------------------
void check_answer(GtkWidget *widget, gpointer data){
    if(current_quiz_index >= quiz_count && extra_question == NULL) return;

    int idx = GPOINTER_TO_INT(data);
    Question *q;
    
    // Check if we're answering the extra question
    if(current_quiz_index >= quiz_count && extra_question != NULL && !extra_question_asked) {
        q = extra_question;
        extra_question_asked = 1;
    } else {
        q = quiz_order[current_quiz_index];
    }

    if(idx < 0 || idx >= NUM_OPTIONS) return;

    char selected = 'A'+idx;
    if(selected == q->correct_answer){
        score++;
        show_feedback("Correct!", TRUE);
    } else {
        show_feedback("Incorrect!", FALSE);
    }

    current_quiz_index++;
    if(timer_source_id!=0){ g_source_remove(timer_source_id); timer_source_id=0;}
    
    g_timeout_add_seconds(1, display_question, NULL);
}

// ------------------- End screen -------------------
void display_end_screen(){
    if(timer_source_id!=0){ g_source_remove(timer_source_id); timer_source_id=0;}
    clear_container(main_container);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL,12);
    gtk_widget_set_halign(vbox,GTK_ALIGN_CENTER);
    gtk_widget_set_valign(vbox,GTK_ALIGN_CENTER);

    // Show score out of original quiz_count (not counting the extra question in total)
    gchar *final = g_strdup_printf("<span size='large'>%s's Score: %d / %d</span>", player_name, score, quiz_count);
    GtkWidget *lbl = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lbl),final);
    g_free(final);
    gtk_box_pack_start(GTK_BOX(vbox), lbl,FALSE,FALSE,0);

    // ------------------- Leaderboard Update -------------------
    if(!leaderboard) leaderboard = g_ptr_array_new();

    gboolean found = FALSE;
    for(guint i=0;i<leaderboard->len;i++){
        LeaderboardEntry *e = g_ptr_array_index(leaderboard,i);
        if(strcmp(e->name, player_name) == 0){
            e->score = score; // Update score
            found = TRUE;
            break;
        }
    }

    if(!found){
        LeaderboardEntry *e = malloc(sizeof(LeaderboardEntry));
        strncpy(e->name, player_name, MAX_PLAYER_NAME - 1);
        e->name[MAX_PLAYER_NAME - 1] = '\0';
        e->score = score;
        g_ptr_array_add(leaderboard,e);
    }

    // ------------------- Quit & Restart Buttons -------------------
    GtkWidget *button_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,20);
    gtk_widget_set_halign(button_box, GTK_ALIGN_CENTER);

    GtkWidget *quit_btn = gtk_button_new_with_label("Quit Game");
    gtk_widget_set_size_request(quit_btn, 150, 40);
    g_signal_connect_swapped(quit_btn, "clicked", G_CALLBACK(gtk_widget_destroy), main_window);
    gtk_box_pack_start(GTK_BOX(button_box), quit_btn, FALSE, FALSE, 0);

    GtkWidget *restart_btn = gtk_button_new_with_label("Restart Game");
    gtk_widget_set_size_request(restart_btn, 150, 40);
    g_signal_connect(restart_btn, "clicked", G_CALLBACK(show_main_menu), NULL);
    gtk_box_pack_start(GTK_BOX(button_box), restart_btn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), button_box, FALSE, FALSE, 10);

    gtk_container_add(GTK_CONTAINER(main_container),vbox);
    gtk_widget_show_all(main_container);
}

// ------------------- Category dialog -------------------
void show_category_dialog_and_start(){
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Select Category", GTK_WINDOW(main_window),
        GTK_DIALOG_MODAL|GTK_DIALOG_DESTROY_WITH_PARENT,"_Start",GTK_RESPONSE_OK,NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *combo = gtk_combo_box_text_new();

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Science");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Arts");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "General Knowledge");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Geography");
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);

    gtk_container_add(GTK_CONTAINER(content), combo);
    gtk_widget_show_all(dialog);

    int resp = gtk_dialog_run(GTK_DIALOG(dialog));
    if(resp == GTK_RESPONSE_OK){
        const char *cat = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
        if(cat) {
            strncpy(selected_category, cat, sizeof(selected_category) - 1);
            selected_category[sizeof(selected_category) - 1] = '\0';
        }
        setup_quiz_screen_for_category(selected_category);
    }
    gtk_widget_destroy(dialog);
}

// ------------------- Setup quiz -------------------
void setup_quiz_screen_for_category(const char *category){
    // Filter questions by category
    Question **filtered = g_new(Question*, num_questions);
    int count = 0;
    for(int i=0;i<num_questions;i++){
        if(strcmp(questions[i].category, category)==0)
            filtered[count++] = &questions[i];
    }
    if(count==0) filtered[count++] = &questions[0]; // fallback

    // Shuffle
    shuffle_ptr_array(filtered,count);

    // Free previous order
    if(quiz_order) g_free(quiz_order);
    quiz_order = g_new(Question*, count);
    for(int i=0;i<count;i++) quiz_order[i]=filtered[i];
    quiz_count = count;
    current_quiz_index = 0;
    score = 0;
    lifeline_5050_used = 0;
    lifeline_skip_used = 0;
    skipped_question_index = -1;
    extra_question = NULL;
    extra_question_asked = 0;

    g_free(filtered);

    display_question(NULL);
}

// ------------------- Main menu -------------------
void show_main_menu(GtkWidget *widget, gpointer data){
    clear_container(main_container);
    show_username_dialog(); // ask name at start

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL,14);
    gtk_widget_set_halign(vbox,GTK_ALIGN_CENTER);
    gtk_widget_set_valign(vbox,GTK_ALIGN_CENTER);
    gtk_container_set_border_width(GTK_CONTAINER(vbox),20);

    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='xx-large' weight='bold' foreground='#3A94FF'>C Quiz Battle</span>");
    gtk_box_pack_start(GTK_BOX(vbox), title,FALSE,FALSE,0);

    GtkWidget *start_btn = gtk_button_new_with_label("Start Quiz");
    gtk_widget_set_size_request(start_btn,240,46);
    g_signal_connect(start_btn,"clicked",G_CALLBACK(show_category_dialog_and_start),NULL);
    gtk_box_pack_start(GTK_BOX(vbox), start_btn,FALSE,FALSE,6);

    GtkWidget *leader_btn = gtk_button_new_with_label("View Leaderboard");
    gtk_widget_set_size_request(leader_btn,240,46);
    g_signal_connect(leader_btn,"clicked",G_CALLBACK(show_leaderboard_dialog),NULL);
    gtk_box_pack_start(GTK_BOX(vbox), leader_btn,FALSE,FALSE,6);

    GtkWidget *exit_btn = gtk_button_new_with_label("Exit");
    gtk_widget_set_size_request(exit_btn,240,46);
    g_signal_connect_swapped(exit_btn,"clicked",G_CALLBACK(gtk_widget_destroy),main_window);
    gtk_box_pack_start(GTK_BOX(vbox), exit_btn,FALSE,FALSE,6);

    gtk_container_add(GTK_CONTAINER(main_container),vbox);
    gtk_widget_show_all(main_container);
}

// ------------------- Main -------------------
int main(int argc, char *argv[]){
    srand(time(NULL));
    gtk_init(&argc,&argv);

    loadQuestions();

    main_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(main_window), "C Quiz Battle");
    gtk_window_set_default_size(GTK_WINDOW(main_window),800,600);
    g_signal_connect(main_window,"destroy",G_CALLBACK(gtk_main_quit),NULL);

    main_container = gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
    gtk_container_add(GTK_CONTAINER(main_window), main_container);

    show_main_menu(NULL,NULL);

    gtk_widget_show_all(main_window);
    gtk_main();

    // Cleanup
    if(questions){
        for(int i=0;i<num_questions;i++){
            g_free(questions[i].question);
            g_free(questions[i].category);
            for(int j=0;j<NUM_OPTIONS;j++)
                g_free(questions[i].options[j]);
        }
        free(questions);
    }
    if(quiz_order) g_free(quiz_order);
    if(option_buttons) g_ptr_array_free(option_buttons, TRUE);
    if(leaderboard){
        for(guint i=0;i<leaderboard->len;i++){
            free(g_ptr_array_index(leaderboard,i));
        }
        g_ptr_array_free(leaderboard,TRUE);
    }

    return 0;
}