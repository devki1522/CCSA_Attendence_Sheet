#include "crow_include/crow.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <sqlite3.h>
using namespace std;
using namespace crow;


//helper functions
void sendFile(response& res, const string& filename, const string& contentType)
{
	ifstream in(filename);
	if (in) {
		ostringstream contents;
		contents << in.rdbuf();
		in.close();
		res.set_header("Content-Type", contentType);
		res.write(contents.str());
	} else {
		res.code = 500;
		res.write("Not Found.");
	}
	res.end();
}

string htmlEscape(const unsigned char* value)
{
    if (value == nullptr) {
        return "";
    }

    string escaped;
    for (const unsigned char* p = value; *p != '\0'; ++p) {
        switch (*p) {
            case '&':  escaped += "&amp;";  break;
            case '<':  escaped += "&lt;";   break;
            case '>':  escaped += "&gt;";   break;
            case '"':  escaped += "&quot;"; break;
            case '\'': escaped += "&#39;";  break;
            default:   escaped += static_cast<char>(*p); break;
        }
    }
    return escaped;
}


int main(){

    sqlite3* db = nullptr;

    if(sqlite3_open("database/attendence.db", &db) != SQLITE_OK){
        cerr << "could not open database : "<< sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return 1;
    }

    ifstream schemaFile("database/schema.sql");
    if(!schemaFile){
        cerr << " could not open databse/schema.sql" << "\n";
        sqlite3_close(db);
        return 1;
    }

    ostringstream schemaContents;
    schemaContents << schemaFile.rdbuf();
    char * errorMessage = nullptr;
    if (sqlite3_exec(db, schemaContents.str().c_str(), nullptr, nullptr, &errorMessage) != SQLITE_OK){
        cerr << " could not create database table:" << errorMessage << "\n";
        sqlite3_free(errorMessage);
        sqlite3_close(db);
        return 1;
    }

    crow::SimpleApp app;
    // load the welcome page and have links for attendees and admins
    CROW_ROUTE(app, "/")([]( response& res){
        sendFile(res, "public/index.html", "text/html");
        return;
    });

    // load the form and use the POST method to get the atttendee data as well saves data into a database
    CROW_ROUTE(app, "/check-in").methods(HTTPMethod::GET, HTTPMethod::POST)
    ([&]( request & req, response& res){
        if(req.method == HTTPMethod::GET){
            sendFile(res, "public/check-in.html", "text/html");    
            return;        
        }
        else{
            const auto form = req.get_body_params();
            const char* firstName = form.get("firstname");
            const char* lastName = form.get("lastname");
            const char* studentNumber = form.get("studentNumber");
            const char* email = form.get("email");
            
            //make sure the input are not empty strings
            if (firstName == nullptr || lastName == nullptr || studentNumber == nullptr || email == nullptr ||
                firstName[0] == '\0' || lastName[0] == '\0' || studentNumber[0] == '\0' || email[0] == '\0') {
                res.code = 400;
                res.write("Name, Student Number and Email are required.");
            } else {
                sqlite3_stmt* statement = nullptr;

                // create a sql inquiry 
                const char* sql = 
                "INSERT INTO attendees "
                "(first_name, last_name, student_number, email)"
                "values(?,?,?,?);";

                if(sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK){
                    cerr << "could not prepare check -in." << sqlite3_errmsg(db) << "\n";
                    res.code = 500;
                    res.write("could not save check-in.");
                }else{
                    sqlite3_bind_text(statement, 1, firstName, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 2, lastName, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 3, studentNumber, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 4, email, -1, SQLITE_TRANSIENT);
                    if(sqlite3_step(statement) == SQLITE_DONE){
                        res.write("check-in sucessfull. Thank you for  Attending.");
                    }else{
                        res.code =500;
                        res.write("could not save check-in.");   
                    }
                    sqlite3_finalize(statement);
                }
            }

        res.end();
        }       
        
    });


    // loads the login page and helps admins get the full attendence sheet 
    CROW_ROUTE(app, "/login").methods(HTTPMethod::GET, HTTPMethod::POST)
    ([&]( request& req, response& res){
        if(req.method == HTTPMethod::GET){
            sendFile(res, "public/login.html", "Text/Html");
            return;
        }     

        const auto form = req.get_body_params();
        const char* inputUsername = form.get("username");
        const char* inputPassword = form.get("password");

        const char* userName = "admin";
        const char* password = "CCSA@123";

        //make sure the inputs are not empty.
        if(inputUsername == nullptr || inputPassword == nullptr || inputUsername[0] == '\0' || inputPassword[0] == '\0'){
            res.code = 400;
            res.write("username and password are required.");

        }

        // make sure the credentials match
        else if(string(inputUsername) != userName || string(inputPassword) != password){
            res.code = 401;
            res.write("username or password is incorrect.");
        }
        
        // load the database and print out the attendence sheet
        else{

            const char* sql =
            "SELECT first_name, last_name, student_number, email, checked_in_at "
            "FROM attendees ORDER BY checked_in_at DESC;";

            sqlite3_stmt* statement = nullptr;

            if(sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK){
                res.code = 500;
                res.write("could not load the list.");
            }

            else{
                ostringstream attendeeList;
                attendeeList << "<!doctype html><html lang=\"en\"><head>"
                             << "<meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
                             << "<meta name=\"theme-color\" content=\"#07152e\"><title>Attendance Sheet | CCSA</title>"
                             << "<link rel=\"stylesheet\" href=\"/static/style.css\">"
                             << "</head><body><main class=\"page-shell\">"
                             << "<a class=\"brand compact\" href=\"/\" aria-label=\"Conestoga Cybersecurity Association home\"><img src=\"/static/ccsa-logo.png\" alt=\"Conestoga Cybersecurity Association\"></a>"
                             << "<p class=\"eyebrow\">Club administration</p><h1>Attendance sheet</h1>"
                             << "<p class=\"intro\">Recent event check-ins</p><div class=\"table-wrap\"><table><thead><tr>"
                             << "<th>First name</th><th>Last name</th>"
                             << "<th>Student number</th><th>Email</th><th>Checked in</th>"
                             << "</tr></thead><tbody>";

                int result;
                

                //transfer the data from the databse to attendeeList for printing
                while((result = sqlite3_step(statement)) == SQLITE_ROW){
                    attendeeList
                        << "<tr><td>" << htmlEscape(sqlite3_column_text(statement, 0)) << "</td>"
                        << "<td>" << htmlEscape(sqlite3_column_text(statement, 1)) << "</td>"
                        << "<td>" << sqlite3_column_int64(statement, 2) << "</td>"
                        << "<td>" << htmlEscape(sqlite3_column_text(statement, 3)) << "</td>"
                        << "<td>" << htmlEscape(sqlite3_column_text(statement, 4)) << "</td></tr>";
                }

                attendeeList << "</tbody></table></div>"
                             << "<p class=\"form-footer\"><a class=\"text-link\" href=\"/\">← Back to welcome page</a></p>"
                             << "</main></body></html>";

                sqlite3_finalize(statement);

                if(result != SQLITE_DONE){
                    res.code = 500;
                    res.write("could not read records.");
                }
                
                //print the list
                else{
                    res.set_header("Content-Type", "text/html; charset=utf-8");
                    res.write(attendeeList.str());
                }
            }
            
        }

        res.end();
    });

    CROW_ROUTE(app, "/health")([]{
        crow::json::wvalue response;
        response["status"] = "ok";
        return response;

    });


    app.port(27000).multithreaded().run();
    return 0;
    
}
