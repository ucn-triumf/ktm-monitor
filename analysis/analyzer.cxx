/*
   MIDAS analyzer for UCN KTM (Kicker Timing Module)
   Display beam notch for kicker alignment

   Derek Fujimoto
   Nov 2025
*/

#include <stdio.h>
#include <iostream>
#include <cmath>

#include "manalyzer.h"
#include "midasio.h"

#include "TCanvas.h"
#include "TH1D.h"
#include "TGraph.h"
#include "TAttLine.h"
#include "TPaveText.h"
#include "TText.h"


// post-trigger: 20 us = 1000

struct DT5724Display: public TARunObject
{
   uint32_t clock_freq; // MHz
   int fCounter; 
   uint32_t rms_npts; // number of points over which to calculate the rms. Must be an even number
   uint32_t notch_us;
   const static int NCHAN = 2;
   TCanvas *fCanvas_raw;
   TCanvas *fCanvas_stdev;
   TCanvas *fCanvas_stdev_mean;
   TCanvas *fCanvas_display;
   TH1D* hist_display;
   TH1D* hist_raw[NCHAN];
   TH1D* hist_stdev[NCHAN];
   TH1D* hist_integrated[NCHAN];
   TGraph *notch_start, *notch_stop;
   TPaveText *text;
   float convert2beamuA; // fudge factor to convert from digitizer frontend to beam current in uA

   DT5724Display(TARunInfo* runinfo): TARunObject(runinfo)
   {
      printf("DT5724Display::ctor!\n");
      fModuleName = "DT5724Display";
      fCanvas_raw = new TCanvas("Raw", "DT5724 Output RAW", 1200, 800);
      fCanvas_stdev = new TCanvas("STDEV", "DT5724 Output STDEV", 1200, 800);
      fCanvas_display = new TCanvas("Notch Display", "DT5724 Output STDEV Display", 1200, 800);
   }

   ~DT5724Display()
   {
      printf("DT5724Display::dtor!\n");
      if (fCanvas_raw)
         delete fCanvas_raw;
      fCanvas_raw = NULL;

      if (fCanvas_stdev)
         delete fCanvas_stdev;
      fCanvas_stdev = NULL;

      if (fCanvas_display)
         delete fCanvas_display;
      fCanvas_display = NULL;
   }

   void BeginRun(TARunInfo* runinfo)
   {
      printf("BeginRun, run %d, file %s\n", runinfo->fRunNo, runinfo->fFileName.c_str());
      uint32_t run_start_time_binary = 0;
      runinfo->fOdb->RU32("Runinfo/Start time binary", &run_start_time_binary);
      time_t run_start_time = run_start_time_binary;
      printf("ODB Run start time: %d: %s", (int)run_start_time, ctime(&run_start_time));
      fCounter = 0;
      runinfo->fRoot->fOutputFile->cd(); // select correct ROOT directory

      // get settings from ODB
      runinfo->fOdb->RU32("Equipment/FEDT5724/Settings/Analyzer/clock_freq_MHz", &clock_freq);
      runinfo->fOdb->RU32("Equipment/FEDT5724/Settings/Analyzer/stdev_npts", &rms_npts);
      runinfo->fOdb->RU32("Equipment/FEDT5724/Settings/Analyzer/notch_size_us", &notch_us);
      runinfo->fOdb->RF("Equipment/FEDT5724/Settings/Analyzer/adc2uA", &convert2beamuA);

      // get length of bank
      uint32_t bank_length;
      runinfo->fOdb->RU32("Equipment/FEDT5724/Settings/DT5724/Sample Length", &bank_length);
      bank_length -= 1;

      // make histograms
      hist_display = new TH1D("hist_display", "", bank_length/rms_npts-1, 0, bank_length/clock_freq);
      for(int i=0; i<NCHAN; i++){

         hist_raw[i] = new TH1D(std::string("hist")+i+"_raw", "", bank_length, 0, bank_length/clock_freq);
         hist_integrated[i] = new TH1D(std::string("hist")+i+"_int", "",bank_length/rms_npts, 0, bank_length/clock_freq);
         hist_stdev[i] = new TH1D(std::string("hist")+i+"_stdev", "", bank_length/rms_npts, 0, bank_length/clock_freq);
      }

      // draw trigger lines
      // post-trigger: 20 us = 1000
      uint32_t npost_trigger;
      runinfo->fOdb->RU32("Equipment/FEDT5724/Settings/DT5724/Post Trigger", &npost_trigger);
      notch_start = new TGraph(2);
      notch_stop = new TGraph(2);

      double pos = (bank_length-npost_trigger*2)/clock_freq;
      notch_start->SetPoint(0, pos, 0.0);
      notch_start->SetPoint(1, pos, 200.0);

      notch_stop->SetPoint(0, pos + notch_us, 0.0);
      notch_stop->SetPoint(1, pos + notch_us, 200.0);

      notch_start->SetLineColor(2);
      notch_start->SetLineStyle(kDashed);
      notch_stop->SetLineColor(2);
      notch_stop->SetLineStyle(kDashed);

      // text on the graph
      text = new TPaveText(pos, 0, pos+notch_us, 120, "NB");
      TText *textline = text->AddText("  <-- Kicker Ramp Interval -->  ");
      text->SetFillColorAlpha(0, 0);
      textline->SetTextColor(2);

      // setup histogram properties
      TH1D** hist_list[3] = {hist_raw, hist_integrated, hist_stdev};
      for(int i=0; i<3; i++){
         for(int j=0; j<NCHAN; j++){

            hist_list[i][j]->SetStats(0); // no stats box

            hist_list[i][j]->GetXaxis()->SetTitle("Time (us)");
            hist_list[i][j]->GetXaxis()->CenterTitle(true);
            hist_list[i][j]->GetXaxis()->SetTitleSize(0.05);

            char title[4];
            sprintf(title, "CH%d", j);
            hist_list[i][j]->GetYaxis()->SetTitle(title);
            hist_list[i][j]->GetYaxis()->CenterTitle(true);
            hist_list[i][j]->GetYaxis()->SetTitleSize(0.05);
         }
      }

      // display hist
      hist_display->SetStats(0); // no stats box
      hist_display->GetXaxis()->SetTitle("Time (us)");
      hist_display->GetXaxis()->CenterTitle(true);
      hist_display->GetXaxis()->SetTitleSize(0.05);

      hist_display->GetYaxis()->SetTitle("Beam Current (uA)");
      hist_display->GetYaxis()->CenterTitle(true);
      hist_display->GetYaxis()->SetTitleSize(0.05);

      // setup display
      fCanvas_raw->Divide(1, NCHAN);
      fCanvas_stdev->Divide(1, NCHAN);
      for(int i=0; i<NCHAN; i++){
         fCanvas_raw->cd(i+1);
         hist_raw[i]->Draw();

         fCanvas_stdev->cd(i+1);
         hist_stdev[i]->Draw();
      }

      // final display canvas: CH0, non-averaged STDEV
      fCanvas_display->cd(0);
      hist_display->Draw();
      text->Draw();
      notch_start->Draw("l");
      notch_stop->Draw("l");
   }

   void EndRun(TARunInfo* runinfo)
   {
      printf("EndRun, run %d, events %d\n", runinfo->fRunNo, fCounter);
      uint32_t run_stop_time_binary = 0;
      runinfo->fOdb->RU32("/Runinfo/Stop time binary", &run_stop_time_binary);
      time_t run_stop_time = run_stop_time_binary;
      printf("ODB Run stop time: %d: %s", (int)run_stop_time, ctime(&run_stop_time));
      fCanvas_raw->SaveAs("canvas_raw.pdf");
      fCanvas_stdev->SaveAs("canvas_stdev.pdf");
   }

   void NextSubrun(TARunInfo* runinfo)
   {
      printf("NextSubrun, run %d, file %s\n", runinfo->fRunNo, runinfo->fFileName.c_str());
   }

   void PauseRun(TARunInfo* runinfo)
   {
      printf("PauseRun, run %d\n", runinfo->fRunNo);
   }

   void ResumeRun(TARunInfo* runinfo)
   {
      printf("ResumeRun, run %d\n", runinfo->fRunNo);
   }

   double GetRMSRange(TH1D* hist, int start, int stop){
      /* calculate stdev over a range of bins

      Args:
         hist (TH1D*): TH1D histogram
         start (int): index to start calculation (inclusive)
         stop (int): index to end calculation (exclusive)

      Returns:
         double: standard deviation of the bin contents between [start, stop[
      */

      double mean = 0;
      double std = 0;

      // get the mean
      for(int i=start; i<stop; i++){
         mean += hist->GetBinContent(i);
      }
      mean /= stop-start;

      // get stdev
      for(int i=start; i<stop; i++){
         std += pow(hist->GetBinContent(i)-mean, 2);
      }
      return sqrt(std/(stop-start));
   }

   TAFlowEvent* Analyze(TARunInfo* runinfo, TMEvent* event, TAFlags* flags, TAFlowEvent* flow)
   {
      printf("Analyze, run %d, event serno %d, id 0x%04x, data size %d, ", runinfo->fRunNo, event->serial_number, (int)event->event_id, event->data_size);

      // get the data
      TMBank* bslow = event->FindBank("D724");
      if (bslow) {

        // get bank data
        uint32_t* bank_data = reinterpret_cast<uint32_t*>(event->GetBankData(bslow));
        if (bank_data) {

            std::cout << "bank size " << GetDT5724EventSize(bank_data)-4;

            // number of words in the event bank
            int nwords = (int)GetDT5724EventSize(bank_data);
            nwords -= 4;// n words without header

            // nwords per channel
            int nwords_per_ch = nwords / 2;

            // iterate over the N words in each channel
            for(int i=0; i<nwords_per_ch; i++)
            {
               for(int j=0; j<NCHAN; j++)
               {
                  // CH1 - add an additional offset for getting the next channel
                  hist_raw[j]->SetBinContent(i*2, bank_data[i+4+nwords_per_ch*j] & 0xFFFF);
                  hist_raw[j]->SetBinContent(i*2+1, bank_data[i+4+nwords_per_ch*j]>>16 & 0xFFFF);
               }
            }

            // get the stdev over rms_npts bins
            for(int j=0; j<NCHAN; j++){
               for(int i=0; i<=hist_integrated[j]->GetNbinsX(); i++){

                  // stdev for single event
                  hist_stdev[j]->SetBinContent(i,
                     GetRMSRange(hist_raw[j], i*rms_npts, (i+1)*rms_npts)*convert2beamuA);

                  // cumulative stdev
                  hist_integrated[j]->SetBinContent(i, hist_stdev[j]->GetBinContent(i) + \
                                                       hist_integrated[j]->GetBinContent(i));
               }
            }

            // set display hist
            for(int i=0; i<hist_stdev[0]->GetNbinsX(); i++){
               hist_display->SetBinContent(i, hist_stdev[0]->GetBinContent(i));
            }

            // set text position rounded to nearest 10
            text->SetY2(hist_display->GetMaximum());

            // iterate event counter
            fCounter++;
        }

         std::cout << std::endl;
      }

      std::string time = "Event Epoch Time: ";

      for(int j=0; j<NCHAN; j++){
         hist_raw[j]->SetTitle((time+std::to_string(event->time_stamp)).c_str());
      }

      // update display
      fCanvas_raw->Modified();
      fCanvas_raw->Draw();
      fCanvas_raw->Update();

      fCanvas_stdev->Modified();
      fCanvas_stdev->Draw();
      fCanvas_stdev->Update();

      return flow;
   }

   uint32_t GetDT5724EventSize(uint32_t* bank_data)    {return bank_data[0] & 0xFFFFFFF;}
   uint32_t GetDT5724ChannelMask(uint32_t* bank_data)  {return bank_data[1] & 0xF;}
   uint32_t GetDT5724TrgRegister(uint32_t* bank_data)  {return bank_data[1]>>21 & 0x3;}
   uint32_t GetDT5724EventCtr(uint32_t* bank_data)     {return bank_data[2] & 0xFFFFFF;}
   uint32_t GetDT5724TrgTimeTag(uint32_t* bank_data)   {return bank_data[3];}

   std::vector<uint32_t> GetDT5724BankData(uint32_t* bank_data, int ch)
   {
      // number of words in the event bank
      int nwords = (int)GetDT5724EventSize(bank_data);

      // n words without header
      nwords -= 4;

      // nwords per channel
      int nwords_per_ch = nwords / 2;

      // setup output
      std::vector<uint32_t> output = std::vector<uint32_t>();
      output.reserve(nwords);

      // get offset for channel
      int offset = ch*nwords_per_ch;

      // get samples from each word for CH0
      // Assume event is in standard mode with no zero length encoding
      for(int i=4+offset; i<nwords_per_ch+offset; i++)
      {
          output.push_back(bank_data[i] & 0xFFFF);
          output.push_back(bank_data[i]>>16 & 0xFFFF);
      }

      return output;
   }

   void AnalyzeSpecialEvent(TARunInfo* runinfo, TMEvent* event)
   {
      printf("AnalyzeSpecialEvent, run %d, event serno %d, id 0x%04x, data size %d\n", runinfo->fRunNo, event->serial_number, (int)event->event_id, event->data_size);
   }
};

class DT5724DisplayFactory: public TAFactory
{
public:
   void Init(const std::vector<std::string> &args)
   {
      printf("Init!\n");
   }

   void Finish()
   {
      printf("Finish!\n");
   }

   TARunObject* NewRunObject(TARunInfo* runinfo)
   {
      printf("NewRunObject, run %d, file %s\n", runinfo->fRunNo, runinfo->fFileName.c_str());
      return new DT5724Display(runinfo);
   }
};

static TARegister tar(new DT5724DisplayFactory);

/* emacs
 * Local Variables:
 * tab-width: 8
 * c-basic-offset: 3
 * indent-tabs-mode: nil
 * End:
 */
