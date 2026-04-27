#include "branch_predictor.h"
#include <iostream>

void BimodalPredict(Bimodal &b, unsigned long addr, char outcome){
    unsigned int index;
    bool prediction = b.predict(addr, index);   //predict
    bool actual = (outcome == 't');
    
    b.count_prediction(prediction, actual); 
    b.update(actual, index);        //update
}

void GsharePredict(GShare &g, unsigned long addr, char outcome){
    unsigned int index;
    bool prediction = g.predict(addr, index);       //predict
    bool actual = (outcome == 't');
    
    g.count_prediction(prediction, actual);
    g.update_counter(actual, index);        //update the counter and ghr
    g.update_ghr(actual);
}

void HybridPredict(Hybrid &h, Bimodal &b_h, GShare &g_h, unsigned long addr, char outcome){
    unsigned int ind_hybrid, ind_bimodal, ind_gshare;
    bool actual = (outcome == 't');

    bool pred_binomial = b_h.predict(addr, ind_bimodal);    //predict for binomial
    bool b_is_correct = (pred_binomial == actual);          //predict was correct or wrong for this

    bool pred_gshare = g_h.predict(addr, ind_gshare);       //predict for gshare
    bool g_is_correct = (pred_gshare == actual);            //predict was correct or wrong for this

    bool pred_hybrid = h.predict(addr, ind_hybrid);         //counter val
    if (pred_hybrid) {              //if above 2 then gshare
        pred_hybrid = pred_gshare;
        g_h.update_counter(actual, ind_gshare);
    }
    else {          //if below 2 then binomial
        pred_hybrid = pred_binomial;
        b_h.update(actual, ind_bimodal);
    }

    g_h.update_ghr(actual);     //still keep track of true and false
    
    h.count_prediction(pred_hybrid, actual);
    h.update(actual, ind_hybrid, b_is_correct, g_is_correct);
}
