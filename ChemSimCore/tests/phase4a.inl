CASE("All cabinet entries dispense through the advertised container") {
  char list[32768];
  REQUIRE(!chemsim_supply_list_json_utf8(s,list,sizeof list));
  auto items=nlohmann::json::parse(list);
  CHECK(items.size()>=80);
  for (const auto& row:items) {
    reset();
    const auto key=row.at("id").get<std::string>();
    CAPTURE(key);
    auto container=row.at("container");
    if (container=="powder" || container=="alkali") {
      g(key.c_str(),.05);
      CHECK(snap().liquid_volume_litres==0);
      CHECK(snap().solid_volume_litres>0);
      ml("water",50);
    } else ml((key+"-supply").c_str(),1);
    CHECK(std::isfinite(snap().ph));
    tick();
    for (const auto& [name,moles]:s->vessels.at(1).mol) CHECK(moles>=-1e-12);
  }
}

CASE("Spectra scale with concentration and resolve actual complexes") {
  float nm=0,peak=0,a[371];
  auto scan=[&] {
    REQUIRE(!chemsim_vessel_get_uvvis_spectrum(s,1,371,a,&nm,&peak));
    CHECK(peak==*std::max_element(a,a+371));
    if (peak>0) CHECK(a[int(nm)-380]==peak);
  };
  ml("water",99);
  scan(); CHECK(peak==0); CHECK(nm==0);
  ml("KMnO4-supply",1);
  scan(); CHECK(nm>=525); CHECK(nm<=530);
  float before=peak;
  ml("water",100); scan(); CHECK(peak==Approx(before*.5));
  reset(); ml("CuSO4",1); scan(); CHECK(nm==750);
  ml("NH3-1M",5); scan(); CHECK(nm==610);
  reset(); ml("FeCl3-supply",1); ml("KSCN-supply",10);
  scan(); CHECK(std::abs(nm-480)<=1);
  CHECK(n("FeSCN")+n("SCN")==Approx(.0001));
  const double amount=n("FeSCN");
  ml("water",100); CHECK(n("FeSCN")<amount);
  CHECK(n("FeSCN")+n("Fe3")==Approx(.0001));
  reset(); ml("water",10);
  for (int i=1;i<=4;++i) {
    REQUIRE(chemsim_vessel_set_indicator(s,1,i)); scan(); CHECK(peak>0);
  }
  CHECK(chemsim_vessel_get_uvvis_spectrum(s,1,1,a,&nm,&peak));
  CHECK(chemsim_vessel_get_uvvis_spectrum(s,1,371,nullptr,&nm,&peak));
}

CASE("Prussian blue attenuates the red band until filtration") {
  ml("water",110); ml("FeCl3-supply",40); ml("K4[Fe(CN)6]-supply",30);
  CHECK(n("Prussian")==Approx(.001));
  const auto v=snap();
  CHECK(v.precipitate_height_m>0);
  CHECK(v.absorbance_rgb[0]>v.absorbance_rgb[1]);
  CHECK(v.absorbance_rgb[1]>v.absorbance_rgb[2]);
  float nm=0,peak=0,bins[371];
  REQUIRE(!chemsim_vessel_get_uvvis_spectrum(s,1,371,bins,&nm,&peak));
  CHECK(nm==700); CHECK(peak>0);
  REQUIRE(chemsim_vessel_reset(s,2,25)); REQUIRE(chemsim_vessel_reset(s,3,25));
  double grams=0;
  REQUIRE(chemsim_filter_recover(s,1,s,2,s,3,&grams));
  CHECK(grams==Approx(.85924));
  REQUIRE(!chemsim_vessel_get_uvvis_spectrum(s,2,371,bins,&nm,&peak));
  CHECK(peak<1e-6f);
}

CASE("Precipitates, metals and conditional cobalt equilibrium") {
  for (auto [a,b,solid]:{std::tuple{"Pb(CH3COO)2","Na2S","PbS"},
       {"Cd(NO3)2","Na2S","CdS"},{"MnSO4","Na2S","MnS"},{"ZnSO4","Na2S","ZnS"},
       {"MgSO4","NaOH","Mg(OH)2"},{"FeSO4","NaOH","Fe(OH)2"},{"CuCl2","Na2S","CuS"}}) {
    reset(); ml(a,1); ml(b,3); CHECK(n(solid)>.00099); CHECK(snap().turbidity>0);
  }
  reset(); ml("NiSO4",1); ml("DMG",2); ml("NH3-1M",3);
  CHECK(n("NiDMG")==Approx(.001));
  reset(); ml("CoCl2",1); ml("NaCl",3);
  double cold=n("CoCl4"); heat(1450); tick();
  CHECK(n("CoCl4")>cold); CHECK(n("CoCl4")+n("Co")==Approx(.001));
  CHECK(n("Cl")+4*n("CoCl4")==Approx(.005));
  ml("water",200); CHECK(n("CoCl4")<cold);
  for (const char* metal:{"Mg","Al","Fe"}) {
    reset(); ml("CuCl2",1); g(metal,.1); CHECK(n("coating")>.00099);
    reset(); ml("HCl-1M",5); g(metal,.1); CHECK(n("H2")>0);
  }
  reset(); ml("AgNO3",1);g("Cu",.1);CHECK(n("AgMetal")==Approx(.001));
  reset(); ml("CuCl2",1);g("Ag",.1);CHECK(n("Cu")==Approx(.001));
}

CASE("Acid and neutral reduction branches, sulfur and iodine") {
  for (auto reductant:{"H2O2-1M","H2C2O4"}) {
    reset(); ml("H2SO4-1M",5); ml("KMnO4",2); ml(reductant,5);
    CHECK(n("Mn")==Approx(.002)); CHECK(snap().bubble_rate_hz>0);
  }
  reset(); ml("KMnO4",2); ml("H2O2-1M",3);
  CHECK(n("MnO2")==Approx(.002)); CHECK(snap().precipitate_rgb[0]>.15);
  reset(); ml("KMnO4",1);ml("FeSO4",3); tick(); CHECK(n("MnO2")>0);
  reset(); ml("H2SO4-1M",8);ml("K2Cr2O7",1);ml("FeSO4",6);
  CHECK(n("Cr")==Approx(.002)); CHECK(n("Fe3")==Approx(.006));
  reset();ml("Na2S2O3",1);ml("HCl-1M",2);CHECK(n("sulfur")==Approx(.001));
  CHECK((snap().hazard_flags & CHEM_TOXIC)!=0);
  reset();ml("KI",2);ml("NaClO-1M",1);CHECK(n("I2")==Approx(.001));
  g("starch",.2);CHECK(n("starchI")==Approx(.001));
  ml("Na2S2O3",2); CHECK(n("starchI")==0); CHECK(n("I")==Approx(.002));
  for (auto solvent:{"hexane","toluene"}) {
    reset();ml("iodine",20); ml(solvent,10);
    CHECK(snap().organic_layer_fraction==Approx(1./3));
    CHECK(snap().organic_absorbance_rgb[1]>0);
    CHECK(n("I2")+n("Iorg")==Approx(.00002));
    ml("water",40); tick(); CHECK(n("I2")+n("Iorg")==Approx(.00002));
  }
  for (auto acid:{"salicylic-acid","oxalic-acid","citric-acid","acetic-acid-1M"}) {
    reset();ml(acid,1);ml("NaHCO3",3); CHECK(n("CO2")>=.00099);
    auto gas=n("CO2"); tick(); CHECK(n("CO2")==Approx(gas));
  }
}

CASE("Titration measures only successful instrument deliveries") {
  ChemTitrationSummary summary{};
  ChemTitrationPoint points[401];
  REQUIRE(chemsim_titration_start(s,1,1));
  ml("HCl-1M",10);ml("water",50);REQUIRE(chemsim_vessel_set_indicator(s,1,3));
  REQUIRE(!chemsim_titration_start(s,1,1));
  CHECK(chemsim_instrument_dose_ml(s,1,"missing",.05));
  for (int i=0;i<400;++i) REQUIRE(!chemsim_instrument_dose_ml(s,1,"NaOH",.05));
  REQUIRE(!chemsim_titration_read(s,1,&summary,points,401));
  CHECK(summary.count==401);CHECK(points[400].ml==Approx(20));
  CHECK(std::abs(summary.endpoint_ml-10)<.06);
  CHECK(summary.slope>30);CHECK(summary.high_ph==7.6);
  CHECK(points[400].ph==Approx(snap().ph));
  CHECK(!chemsim_titration_start(s,1,0));
  CHECK(!chemsim_titration_read(s,1,&summary,nullptr,0));CHECK(!summary.count);
}

CASE("All five chapters, including separation and evidence gates") {
  int counts[6]{};
  for (const auto& [key,contract]:s->contracts) {
    ++counts[contract.chapter];
    const bool forensic=contract.type=="forensic";
    const auto original=s->vessels.at(1).mol;
    CHECK(chemsim_career_start(s,1,key.c_str(),30,0,!forensic));
    if (contract.unlock) CHECK(chemsim_career_start(s,1,key.c_str(),contract.unlock-1,0,forensic));
    CHECK(s->vessels.at(1).mol==original);
    CHECK(!chemsim_career_start(s,1,key.c_str(),contract.unlock,0,forensic));
    CHECK(!chemsim_career_start(s,1,key.c_str(),0,1,forensic));
    REQUIRE(!chemsim_contract_setup_vessel(s,1,key.c_str()));
  }
  for(int i=1;i<=5;++i) CHECK(counts[i]==6);
  auto grade=[&](const char* key,const char* guess="",int id=1) {
    ChemContractGrade result{};
    REQUIRE(!chemsim_contract_grade(s,id,key,guess,0,&result));
    return result.score;
  };
  for (auto [key,stock,mls]:{std::tuple{"barite","Na2SO4",5.},
       {"permanganate","KMnO4-supply",10.},{"chromium","Na2SO3",1.5},
       {"blood-red","KSCN-supply",10.},{"prussian","K4[Fe(CN)6]-supply",3.},
       {"tollens","glucose",1.},{"starch-iodine","starch",1.},
       {"phenol-test","FeCl3-supply",10.},{"citrate","NaHCO3",3.},
       {"extraction","hexane",10.},{"iodometry","Na2S2O3-supply",5.}}) {
    CAPTURE(key); REQUIRE(!chemsim_contract_setup_vessel(s,1,key));
    CHECK(grade(key)<100);
    ml(stock,mls); CHECK(grade(key)==100);
  }
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"organic-unknown"));
  CHECK(grade("organic-unknown","C7H6O3")==0);
  ml("FeCl3",1); CHECK(grade("organic-unknown","C7H6O3")==100);
  for (auto [key,probe,answer]:{std::tuple{"case-01","NaCl","Cu²⁺,Ag⁺"},
       {"case-02","Na2SO4","Ba2+,Fe3+"},{"case-03","KI","Na+,Pb2+"},
       {"case-04","NaCl","Li+,Fe3+,Ag+"},{"case-05","Na2CO3","Ca2+,Cu2+,K+"},
       {"case-06","Na2SO4","Sr2+,Cu2+,Ba2+"}}) {
    CAPTURE(key);
    REQUIRE(!chemsim_contract_setup_vessel(s,1,key));
    CHECK(grade(key,answer)==0);
    REQUIRE(!chemsim_observe(s,1,CHEM_SCAN));
    if (s->contracts.at(key).required & CHEM_FLAME) REQUIRE(!chemsim_observe(s,1,CHEM_FLAME));
    ml(probe,5); CHECK(grade(key,answer)==0);
    REQUIRE(chemsim_vessel_reset(s,2,25));REQUIRE(chemsim_vessel_reset(s,3,25));
    double grams=0;
    REQUIRE(chemsim_filter_recover(s,1,s,2,s,3,&grams));
    CHECK(grade(key,"Cu2+",2)==0);CHECK(grade(key,answer,2)==100);
  }
}

CASE("Dispatch is reproducible, opaque and graded as a set") {
  char brief[1024],other[1024];
  for (int tier=1;tier<=3;++tier) for (uint64_t seed=0;seed<100;++seed) {
    REQUIRE(!chemsim_endless_generate(s,seed,tier,1,brief,sizeof brief));
    auto sample=s->vessels.at(1).mol;
    REQUIRE(!chemsim_endless_generate(s,seed,tier,1,other,sizeof other));
    CHECK(sample==s->vessels.at(1).mol); CHECK(std::string(brief)==other);
    auto j=nlohmann::json::parse(brief);
    CHECK(j.size()==5); CHECK(j.at("tier")==tier);
    CHECK(chemsim_vessel_get_composition_json_utf8(s,1,other,sizeof other));
    CHECK(other[0]==0);
    CHECK(snap().liquid_volume_litres==Approx(.05));
    CHECK(snap().precipitate_morphology==0);
    std::string answer;
    for (auto [name,ion]:{std::pair{"OH","OH-"},{"H","H+"},{"K","K+"},{"Cu","Cu2+"},
      {"Co","Co2+"},{"Fe3","Fe3+"},{"Ni","Ni2+"},{"Ag","Ag+"},{"Ca","Ca2+"},
      {"Li","Li+"},{"Ba","Ba2+"},{"Sr","Sr2+"},{"Pb","Pb2+"},{"Na","Na+"}}) {
      if (n(name)<1e-9 || (n("OH")>0 && std::string(name)=="Na")) continue;
      answer+=std::string(answer.empty()?"":",")+ion;
    }
    ChemEndlessGrade result{};
    REQUIRE(!chemsim_endless_evaluate(s,seed,tier,answer.c_str(),1,30,0,&result));
    CHECK(result.exact==1); CHECK(result.score==100);
    CHECK(result.correct_mask==(1<<result.expected_count)-1);
    REQUIRE(!chemsim_endless_evaluate(s,seed,tier,answer.c_str(),99,30,1,&result));
    CHECK(result.score==70);
    REQUIRE(!chemsim_endless_evaluate(s,seed,tier,"X,X",1,30,0,&result));
    CHECK(!result.exact); CHECK(result.score==0); CHECK(result.credits==0);
  }
  auto saved=s->vessels.at(1).mol;
  CHECK(chemsim_endless_generate(s,13,1,1,brief,2));
  CHECK(chemsim_endless_generate(s,13,4,1,brief,sizeof brief));
  CHECK(saved==s->vessels.at(1).mol);
}

CASE("Dispatch privacy survives aliquots, recovery, cloning and reagent additions") {
  char buf[4096];
  REQUIRE(!chemsim_endless_generate(s,721054,3,1,buf,sizeof buf));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_filter_ml(s,1,s,2,1));
  ml("KI",10);
  REQUIRE(chemsim_vessel_reset(s,3,25));
  REQUIRE(chemsim_vessel_reset(s,4,25));
  double grams=0;
  REQUIRE(chemsim_filter_recover(s,1,s,3,s,4,&grams));
  REQUIRE(grams>0);
  auto copy=chemsim_clone(s);
  REQUIRE(copy);
  for (auto id:{2,3,4}) {
    buf[0]='x';
    CHECK(chemsim_vessel_get_composition_json_utf8(copy,id,buf,sizeof buf));
    CHECK(buf[0]==0);
    CHECK(chemsim_vessel_get_last_equation_utf8(copy,id,buf,sizeof buf)==1);
    CHECK(buf[0]==0);
    CHECK(chemsim_vessel_discovery_utf8(copy,id,0,buf,sizeof buf)==1);
    CHECK(chemsim_vessel_reset(copy,id,25));
    CHECK(!chemsim_vessel_get_composition_json_utf8(copy,id,buf,sizeof buf));
  }
  chemsim_destroy(copy);
}

CASE("Only pipetted aliquots advance the receiving titration trace") {
  REQUIRE(!chemsim_contract_setup_vessel(s,1,"neutral-salt"));
  REQUIRE(!chemsim_titration_start(s,1,1));
  REQUIRE(chemsim_vessel_reset(s,2,25));
  REQUIRE(chemsim_vessel_dose_volume_ml(s,2,"NaOH-supply",12.));
  REQUIRE(chemsim_filter_ml(s,2,s,1,1.));
  REQUIRE(!chemsim_pipette_transfer_ml(s,2,s,1,5.));
  CHECK(chemsim_pipette_transfer_ml(s,2,s,1,10.));
  ChemTitrationSummary summary{};
  ChemTitrationPoint points[2];
  REQUIRE(!chemsim_titration_read(s,1,&summary,points,2));
  CHECK(summary.count==2);
  CHECK(summary.indicator==3);
  CHECK(points[1].ml==Approx(5.));
  CHECK(points[1].ph==Approx(snap().ph));
  CHECK(s->vessels.at(2).aqueous==Approx(.006));
}

CASE("Career objectives are attainable at cabinet and scale resolution") {
  for (auto [id,reagent,amount]:{std::tuple{"chromium","sodium-sulfite",.189},
       {"starch-iodine","starch",.05},{"citrate","sodium-bicarbonate",.30},
       {"tollens","glucose",.20},{"golden-rain","potassium-iodide",3.32}}) {
    CAPTURE(id);
    REQUIRE(!chemsim_contract_setup_vessel(s,1,id));
    g(reagent,amount);
    for (int turn=0;turn<10;++turn) tick();
    ChemContractGrade grade{};
    REQUIRE(!chemsim_contract_grade(s,1,id,"",0,&grade));
    CHECK(grade.score==100);
  }
  for (auto [id,stock,drops]:{std::tuple{"barite","sodium-sulfate-supply",100},
       {"permanganate","potassium-permanganate-supply",200},
       {"blood-red","potassium-thiocyanate-supply",200},
       {"prussian","potassium-ferrocyanide-supply",60},
       {"phenol-test","iron-iii-chloride-supply",200},
       {"extraction","hexane-supply",200},
       {"iodometry","sodium-thiosulfate-supply",100}}) {
    CAPTURE(id);
    REQUIRE(!chemsim_contract_setup_vessel(s,1,id));
    for (int i=0;i<drops;++i) REQUIRE(!chemsim_instrument_dose_ml(s,1,stock,.05));
    tick();
    ChemContractGrade grade{};
    REQUIRE(!chemsim_contract_grade(s,1,id,"",0,&grade));
    CHECK(grade.score==100);
  }
}
